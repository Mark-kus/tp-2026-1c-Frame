#include "mediano_plazo.h"
#include "km_cliente.h"
#include "pausa.h"
#include "corto_plazo.h"

static uint32_t tiempo_suspension_ms = 0;
static t_list *timers_suspension = NULL;
static pthread_mutex_t mutex_timers_suspension = PTHREAD_MUTEX_INITIALIZER;

// PIDs con una suspensión YA EN VUELO contra Kernel Memory.
//
// Sacar el timer de la lista alcanza para cancelar una suspensión que todavía no arrancó,
// pero no para una que ya empezó: km_suspender_proceso() tarda segundos (lee cada
// segmento de los sticks con MEMORY_DELAY y lo baja a SWAP). En esa ventana la IO puede
// terminar, y sin esta estructura el proceso volvía a READY, se ponía a EJECUTAR, y
// recién ahí el timer lo pasaba a SUSP. BLOCK: una transición que ni siquiera existe en
// el modelo de 7 estados, y que dejaba sus segmentos en SWAP para siempre.
//
// Con esto, desbloquear_proceso() no lo mueve: deja anotado que la IO terminó y el hilo
// del timer completa BLOCK -> SUSP. BLOCK -> SUSP. READY, que es el camino legal.
typedef struct
{
    uint32_t pid;
    bool io_ya_termino;
} t_suspension_en_vuelo;

static t_list *suspensiones_en_vuelo = NULL;

// Se señaliza cuando una suspensión termina Y el estado del PCB ya quedó actualizado.
// Lo espera traer_a_memoria_para_io(): mirar pcb->estado no alcanza, porque entre que
// Kernel Memory baja los segmentos a SWAP y que el timer marca SUSP. BLOCK hay una
// ventana en la que el PCB dice BLOCK y la memoria ya no está.
static pthread_cond_t cond_suspensiones = PTHREAD_COND_INITIALIZER;

// Ambas estructuras se protegen con mutex_timers_suspension: "ganar la propiedad del
// timer" y "anotarse como suspensión en vuelo" tienen que ser un solo paso atómico, o
// queda un hueco entre los dos por el que se cuela exactamente el bug que esto arregla.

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

// Asume mutex_timers_suspension tomado.
static t_timer_suspension *quitar_timer_sin_lock(uint32_t pid)
{
    if (timers_suspension == NULL)
        return NULL;

    int cantidad = list_size(timers_suspension);
    for (int indice = 0; indice < cantidad; indice++)
    {
        t_timer_suspension *timer_actual = list_get(timers_suspension, indice);
        if (timer_actual != NULL && timer_actual->pid == pid)
            return list_remove(timers_suspension, indice);
    }

    return NULL;
}

// Asume mutex_timers_suspension tomado.
static t_suspension_en_vuelo *buscar_en_vuelo_sin_lock(uint32_t pid)
{
    if (suspensiones_en_vuelo == NULL)
        return NULL;

    for (int indice = 0; indice < list_size(suspensiones_en_vuelo); indice++)
    {
        t_suspension_en_vuelo *actual = list_get(suspensiones_en_vuelo, indice);
        if (actual != NULL && actual->pid == pid)
            return actual;
    }

    return NULL;
}

/**
 * El hilo del timer reclama la suspensión: saca su registro de la lista de timers y, en
 * el MISMO paso, se anota como suspensión en vuelo. Devuelve NULL si alguien ya lo
 * canceló (o sea, si la IO terminó antes de que el timer despertara).
 */
static t_timer_suspension *reclamar_suspension(uint32_t pid)
{
    pthread_mutex_lock(&mutex_timers_suspension);

    t_timer_suspension *mio = quitar_timer_sin_lock(pid);

    if (mio != NULL)
    {
        if (suspensiones_en_vuelo == NULL)
            suspensiones_en_vuelo = list_create();

        t_suspension_en_vuelo *marca = malloc(sizeof(t_suspension_en_vuelo));
        marca->pid = pid;
        marca->io_ya_termino = false;
        list_add(suspensiones_en_vuelo, marca);
    }

    pthread_mutex_unlock(&mutex_timers_suspension);

    return mio;
}

/**
 * El hilo del timer termina su suspensión y se da de baja. Devuelve true si mientras
 * tanto la IO del proceso terminó (y por lo tanto hay que dejarlo en SUSP. READY).
 */
static bool finalizar_suspension(uint32_t pid)
{
    bool io_ya_termino = false;

    pthread_mutex_lock(&mutex_timers_suspension);

    for (int indice = 0; suspensiones_en_vuelo != NULL && indice < list_size(suspensiones_en_vuelo); indice++)
    {
        t_suspension_en_vuelo *actual = list_get(suspensiones_en_vuelo, indice);
        if (actual != NULL && actual->pid == pid)
        {
            io_ya_termino = actual->io_ya_termino;
            free(list_remove(suspensiones_en_vuelo, indice));
            break;
        }
    }

    // Despierta a quien esté esperando para escribirle la memoria a este proceso.
    pthread_cond_broadcast(&cond_suspensiones);
    pthread_mutex_unlock(&mutex_timers_suspension);

    return io_ya_termino;
}

/**
 * Lo llama desbloquear_proceso() cuando termina una IO. Si hay una suspensión en vuelo
 * para ese PID, la marca y devuelve true: el caller NO debe tocar el estado, porque el
 * hilo del timer va a completar la transición hasta SUSP. READY.
 *
 * Si además el timer todavía no arrancó, lo cancela acá mismo (el comportamiento viejo).
 */
static bool avisar_fin_de_io(t_PCB *pcb)
{
    pthread_mutex_lock(&mutex_timers_suspension);

    t_suspension_en_vuelo *en_vuelo = buscar_en_vuelo_sin_lock(pcb->PID);
    if (en_vuelo != NULL)
    {
        en_vuelo->io_ya_termino = true;
        pthread_mutex_unlock(&mutex_timers_suspension);
        log_info(logger, "## (%d) La IO terminó con una suspensión en curso: queda en SUSP. READY", pcb->PID);
        return true;
    }

    t_timer_suspension *timer_suspension = quitar_timer_sin_lock(pcb->PID);

    pthread_mutex_unlock(&mutex_timers_suspension);

    if (timer_suspension != NULL)
    {
        free(timer_suspension);
        log_info(logger, "## (%d) Se elimino el timer de suspension", pcb->PID);
    }

    return false;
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
    t_timer_suspension *mio = reclamar_suspension(pid);
    if (mio == NULL)
        return NULL;

    t_PCB *pcb = mio->pcb;
    free(mio);

    if (pcb == NULL)
    {
        finalizar_suspension(pid);
        return NULL;
    }

    log_info(logger, "## (%d) Vencio el timer de suspension", pid);

    // El pedido a Kernel Memory va SIN mutex_timers_suspension tomado: ese mutex es
    // interior al de los pedidos a KM, y tomarlos al reves seria un deadlock.
    bool suspendido = km_suspender_proceso(pid);

    if (!suspendido)
    {
        log_error(logger, "## (%d) Kernel Memory no pudo suspender el proceso", pid);
        bool io_termino = finalizar_suspension(pid);
        // Si la IO terminó mientras tanto, nadie más lo va a sacar de BLOCK: hay que
        // desbloquearlo acá o queda colgado para siempre.
        if (io_termino)
            desbloquear_proceso(pcb);
        return NULL;
    }

    if (cambiar_estado(pcb, SUSPENDIDO_BLOQUEADO) != 0)
        log_error(logger, "No se pudo pasar el proceso %d a SUSP. BLOCK", pid);

    // La baja va DESPUÉS del cambio de estado, no antes: recién ahora el PCB refleja que
    // sus segmentos están en SWAP. Si se diera de baja antes, un hilo de IO podría
    // despertarse, leer estado == BLOCK, creer que el proceso está residente y escribirle
    // a segmentos que ya no existen.
    bool io_ya_termino = finalizar_suspension(pid);

    // La IO terminó mientras se lo estaba bajando a SWAP: el camino legal es
    // BLOCK -> SUSP. BLOCK -> SUSP. READY, y de ahí lo levanta el mediano plazo.
    if (io_ya_termino && cambiar_estado(pcb, SUSPENDIDO_LISTO) != 0)
        log_error(logger, "No se pudo pasar el proceso %d a SUSP. READY", pid);

    // Liberó memoria: puede haber otro suspendido que ahora entre (incluido este).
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
    pthread_mutex_lock(&mutex_timers_suspension);
    t_timer_suspension *timer_suspension = quitar_timer_sin_lock(pcb->PID);
    pthread_mutex_unlock(&mutex_timers_suspension);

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
        {
            log_debug(logger, "## (%d) sigue suspendido: no entra en memoria sin compactar", pcb->PID);
            continue;
        }

        if (!km_desuspender_proceso(pcb->PID))
        {
            // A diferencia del caso de arriba esto NO es normal: Kernel Memory dijo que
            // entraba y después falló al traerlo. Si se repite, el proceso queda varado
            // en SUSP. READY sin que nadie se entere, así que va como error.
            log_error(logger, "## (%d) Kernel Memory no pudo des-suspenderlo pese a que entraba", pcb->PID);
            continue;
        }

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

bool traer_a_memoria_para_io(t_PCB *pcb)
{
    if (pcb == NULL)
        return false;

    // Primero esperar a que termine una suspensión en vuelo para este PID. Consultar
    // pcb->estado sin esto es leer una verdad a medias: Kernel Memory puede haber bajado
    // ya los segmentos a SWAP mientras el PCB todavía dice BLOCK, y entonces daríamos por
    // residente a un proceso que no lo está.
    pthread_mutex_lock(&mutex_timers_suspension);
    while (buscar_en_vuelo_sin_lock(pcb->PID) != NULL)
        pthread_cond_wait(&cond_suspensiones, &mutex_timers_suspension);
    pthread_mutex_unlock(&mutex_timers_suspension);

    // Si no está suspendido, sus segmentos ya están en memoria principal.
    if (pcb->estado != SUSPENDIDO_BLOQUEADO)
        return true;

    if (!km_desuspender_proceso(pcb->PID))
    {
        log_error(logger, "## (%d) No se pudo traer de SWAP para escribirle el resultado de la IO", pcb->PID);
        return false;
    }

    // Vuelve a BLOCK: recuperó memoria pero sigue bloqueado por la IO que lo bloqueó.
    if (cambiar_estado(pcb, BLOQUEADO) != 0)
        log_error(logger, "No se pudo pasar el proceso %d de SUSP. BLOCK a BLOCK", pcb->PID);

    return true;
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

    // Si hay una suspensión ya en vuelo contra Kernel Memory, este proceso NO se toca:
    // el hilo del timer lo va a dejar en SUSP. READY cuando termine. Moverlo a READY acá
    // provocaba que terminara ejecutando con sus segmentos en SWAP.
    if (avisar_fin_de_io(pcb))
        return;

    if (cambiar_estado(pcb, LISTO) != 0)
    {
        log_error(logger, "No se pudo pasar el proceso %d a READY", pcb->PID);
        return;
    }

    notificar_planificador();
}
