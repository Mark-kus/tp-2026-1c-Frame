#include "mediano_plazo.h"
#include "km_cliente.h"
#include "pausa.h"
#include "corto_plazo.h"

static uint32_t tiempo_suspension_ms = 0;
static t_list *timers_suspension = NULL;
static pthread_mutex_t mutex_timers_suspension = PTHREAD_MUTEX_INITIALIZER;

// Garantiza un solo barrido de des-suspension a la vez. Es el lock mas exterior de
// todos: nunca se toma teniendo otro.
static pthread_mutex_t mutex_desuspension = PTHREAD_MUTEX_INITIALIZER;

// Sin campo `pthread_t`: el hilo del timer es dueño de esta struct y puede liberarla
// apenas arranca, asi que guardar su tid ACA adentro era escribir en memoria ya
// liberada (pthread_create escribe el tid despues de largar el hilo). El tid vive en el
// stack de crear_timer_suspension(), que es el unico que lo necesita.
typedef struct
{
    uint32_t pid;
    t_PCB *pcb;
} t_timer_suspension;

static t_timer_suspension *quitar_timer_de_lista_por_pid(uint32_t pid)
{
    t_timer_suspension *timer_encontrado = NULL;

    pthread_mutex_lock(&mutex_timers_suspension);

    if (timers_suspension != NULL)
    {
        int cantidad = list_size(timers_suspension);
        for (int indice = 0; indice < cantidad; indice++)
        {
            t_timer_suspension *timer_actual = list_get(timers_suspension, indice);
            if (timer_actual != NULL && timer_actual->pid == pid)
            {
                timer_encontrado = list_remove(timers_suspension, indice);
                break;
            }
        }
    }

    pthread_mutex_unlock(&mutex_timers_suspension);

    return timer_encontrado;
}

static void *rutina_timer_suspension(void *arg)
{
    // Se copia el PID antes de dormir: al despertar, el registro puede haber sido
    // liberado por eliminar_timer_suspension() y no se puede desreferenciar.
    uint32_t pid = ((t_timer_suspension *)arg)->pid;

    usleep(tiempo_suspension_ms * 1000);

    // Propiedad por remocion: el que logra sacarlo de la lista es el dueño y el que lo
    // libera. Si eliminar_timer_suspension() llego primero, esto devuelve NULL y no hay
    // nada que hacer. Reemplaza al flag `cancelado`, que se leia despues de que el otro
    // hilo ya podia haber liberado la struct.
    t_timer_suspension *mio = quitar_timer_de_lista_por_pid(pid);
    if (mio == NULL)
        return NULL;

    t_PCB *pcb = mio->pcb;
    free(mio);

    if (pcb == NULL)
        return NULL;

    log_info(logger, "## (%d) Vencio el timer de suspension", pid);

    // El pedido a Kernel Memory va SIN mutex_timers_suspension tomado: ese mutex es
    // interior al de los pedidos a KM, y tomarlos al reves seria un deadlock.
    if (!km_suspender_proceso(pid))
    {
        log_error(logger, "## (%d) Kernel Memory no pudo suspender el proceso", pid);
        return NULL;
    }

    if (cambiar_estado(pcb, SUSPENDIDO_BLOQUEADO) != 0)
        log_error(logger, "No se pudo pasar el proceso %d a SUSP. BLOCK", pid);

    // Liberó memoria: puede haber otro suspendido que ahora entre.
    intentar_desuspender_procesos();

    return NULL;
}

void mediano_plazo_init(t_config *config)
{
    if (config == NULL)
    {
        log_error(logger, "No se pudo inicializar mediano plazo: config nulo");
        return;
    }

    tiempo_suspension_ms = (uint32_t)config_get_int_value(config, "SUSPENSION_TIMEOUT");
    log_info(logger, "Mediano plazo inicializado con SUSPENSION_TIMEOUT = %u ms", tiempo_suspension_ms);

    if (timers_suspension == NULL)
        timers_suspension = list_create();
}

void crear_timer_suspension(t_PCB *pcb)
{
    if (pcb == NULL)
        return;

    if (timers_suspension == NULL)
        timers_suspension = list_create();

    t_timer_suspension *timer_suspension = malloc(sizeof(t_timer_suspension));
    if (timer_suspension == NULL)
    {
        log_error(logger, "No se pudo reservar memoria para el timer del proceso %d", pcb->PID);
        return;
    }

    timer_suspension->pid = pcb->PID;
    timer_suspension->pcb = pcb;

    pthread_mutex_lock(&mutex_timers_suspension);
    list_add(timers_suspension, timer_suspension);
    pthread_mutex_unlock(&mutex_timers_suspension);

    pthread_t hilo_timer;
    if (pthread_create(&hilo_timer, NULL, rutina_timer_suspension, timer_suspension) != 0)
    {
        log_error(logger, "No se pudo crear el timer de suspension para el proceso %d", pcb->PID);
        pthread_mutex_lock(&mutex_timers_suspension);
        int cantidad = list_size(timers_suspension);
        for (int indice = 0; indice < cantidad; indice++)
        {
            t_timer_suspension *timer_actual = list_get(timers_suspension, indice);
            if (timer_actual == timer_suspension)
            {
                list_remove(timers_suspension, indice);
                break;
            }
        }
        pthread_mutex_unlock(&mutex_timers_suspension);
        free(timer_suspension);
        return;
    }

    pthread_detach(hilo_timer);

    // OJO: a partir del pthread_create() de arriba, `timer_suspension` puede haber sido
    // liberado por su propio hilo. No se lo puede volver a desreferenciar; por eso el
    // PID se loguea desde `pcb`, que es del caller.
    log_info(logger, "## (%d) Se creo el timer de suspension", pcb->PID);
}

void eliminar_timer_suspension(t_PCB *pcb)
{
    if (pcb == NULL || timers_suspension == NULL)
        return;

    // Igual que la rutina del timer: el que lo saca de la lista es el que lo libera.
    // El hilo del timer sigue durmiendo, pero al despertar no lo va a encontrar y se
    // va sin tocar nada.
    t_timer_suspension *timer_suspension = quitar_timer_de_lista_por_pid(pcb->PID);
    if (timer_suspension != NULL)
    {
        free(timer_suspension);
        log_info(logger, "## (%d) Se elimino el timer de suspension", pcb->PID);
    }
}

void intentar_desuspender_procesos(void)
{
    // Un solo barrido a la vez. Si ya hay uno corriendo, ese va a ver igual la memoria
    // que se acaba de liberar, asi que no tiene sentido encolar otro.
    if (pthread_mutex_trylock(&mutex_desuspension) != 0)
        return;

    // Snapshot bajo lock, y despues se suelta: adentro se llama a Kernel Memory y a
    // cambiar_estado(), que vuelve a tomar este mismo mutex.
    t_list *candidatos = list_create();

    bloquear_listado_procesos();
    t_list *suspendidos = obtener_lista_por_estado(SUSPENDIDO_LISTO);
    for (int i = 0; i < list_size(suspendidos); i++)
        list_add(candidatos, list_get(suspendidos, i));
    desbloquear_listado_procesos();

    // Prioridad ascendente. El desempate por antiguedad sale gratis: la lista de
    // SUSPENDIDO_LISTO se llena con list_add (o sea, en orden de llegada) y list_sort
    // de commons es estable mientras comparar_prioridad siga siendo <= (no estricto).
    list_sort(candidatos, comparar_prioridad);

    for (int i = 0; i < list_size(candidatos); i++)
    {
        t_PCB *pcb = list_get(candidatos, i);

        // Se sigue con el proximo en vez de cortar: uno mas chico y menos prioritario
        // puede entrar en un hueco que la cabeza de la cola no aprovecha, y frenar toda
        // la cola en la cabeza desperdicia memoria.
        // (La alternativa seria bloqueo estricto por prioridad: cortar en el primero
        // que no entra, para que uno grande no quede postergado indefinidamente.)
        if (!km_proceso_entra_sin_compactar(pcb->PID))
            continue;

        if (!km_desuspender_proceso(pcb->PID))
            continue;

        if (cambiar_estado(pcb, LISTO) == 0)
            notificar_planificador();
    }

    list_destroy(candidatos);

    pthread_mutex_unlock(&mutex_desuspension);
}

void bloquear_proceso(t_PCB *pcb)
{
    if (pcb == NULL)
        return;

    if (cambiar_estado(pcb, BLOQUEADO) != 0)
    {
        log_error(logger, "No se pudo pasar el proceso %d a BLOCK", pcb->PID);
        return;
    }

    crear_timer_suspension(pcb);
}

void desbloquear_proceso(t_PCB *pcb)
{
    if (pcb == NULL)
        return;

    if (pcb->estado == SUSPENDIDO_BLOQUEADO)
    {
        if (cambiar_estado(pcb, SUSPENDIDO_LISTO) != 0)
        {
            log_error(logger, "No se pudo pasar el proceso %d a SUSP. READY", pcb->PID);
            return;
        }

        // Recién ahora es candidato a volver a memoria: estando en SUSP. BLOCK no tenía
        // sentido traerlo, porque igual no podía ejecutar.
        intentar_desuspender_procesos();
        return;
    }

    eliminar_timer_suspension(pcb);

    if (cambiar_estado(pcb, LISTO) != 0)
    {
        log_error(logger, "No se pudo pasar el proceso %d a READY", pcb->PID);
        return;
    }

    notificar_planificador();
}
