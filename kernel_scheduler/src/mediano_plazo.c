#include "mediano_plazo.h"
#include "km_cliente.h"
#include "pausa.h"
#include "corto_plazo.h"

static uint32_t tiempo_suspension_ms = 0;
static t_list *timers_suspension = NULL;
static pthread_mutex_t mutex_timers_suspension = PTHREAD_MUTEX_INITIALIZER;

typedef struct
{
    uint32_t pid;
    bool io_ya_termino;
} t_suspension_en_vuelo;

static t_list *suspensiones_en_vuelo = NULL;

static pthread_cond_t cond_suspensiones = PTHREAD_COND_INITIALIZER;

static pthread_mutex_t mutex_desuspension = PTHREAD_MUTEX_INITIALIZER;

typedef struct
{
    uint32_t pid;
    t_PCB *pcb;
} t_timer_suspension;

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

    pthread_cond_broadcast(&cond_suspensiones);
    pthread_mutex_unlock(&mutex_timers_suspension);

    return io_ya_termino;
}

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

    uint32_t pid = ((t_timer_suspension *)arg)->pid;

    usleep(tiempo_suspension_ms * 1000);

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

    bool suspendido = km_suspender_proceso(pid);

    if (!suspendido)
    {
        log_error(logger, "## (%d) Kernel Memory no pudo suspender el proceso", pid);
        bool io_termino = finalizar_suspension(pid);

        if (io_termino)
            desbloquear_proceso(pcb);
        return NULL;
    }

    if (cambiar_estado(pcb, SUSPENDIDO_BLOQUEADO) != 0)
        log_error(logger, "No se pudo pasar el proceso %d a SUSP. BLOCK", pid);

    bool io_ya_termino = finalizar_suspension(pid);

    if (io_ya_termino && cambiar_estado(pcb, SUSPENDIDO_LISTO) != 0)
        log_error(logger, "No se pudo pasar el proceso %d a SUSP. READY", pid);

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

    log_info(logger, "## (%d) Se creo el timer de suspension", pcb->PID);
}

void eliminar_timer_suspension(t_PCB *pcb)
{
    if (pcb == NULL || timers_suspension == NULL)
        return;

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

    if (pthread_mutex_trylock(&mutex_desuspension) != 0)
        return;

    t_list *candidatos = list_create();

    bloquear_listado_procesos();
    t_list *suspendidos = obtener_lista_por_estado(SUSPENDIDO_LISTO);
    for (int i = 0; i < list_size(suspendidos); i++)
        list_add(candidatos, list_get(suspendidos, i));
    desbloquear_listado_procesos();

    list_sort(candidatos, comparar_prioridad);

    for (int i = 0; i < list_size(candidatos); i++)
    {
        t_PCB *pcb = list_get(candidatos, i);

        if (!km_proceso_entra_sin_compactar(pcb->PID))
        {
            log_debug(logger, "## (%d) sigue suspendido: no entra en memoria sin compactar", pcb->PID);
            continue;
        }

        if (!km_desuspender_proceso(pcb->PID))
        {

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

    pthread_mutex_lock(&mutex_timers_suspension);
    while (buscar_en_vuelo_sin_lock(pcb->PID) != NULL)
        pthread_cond_wait(&cond_suspensiones, &mutex_timers_suspension);
    pthread_mutex_unlock(&mutex_timers_suspension);

    if (pcb->estado != SUSPENDIDO_BLOQUEADO)
        return true;

    if (!km_desuspender_proceso(pcb->PID))
    {
        log_error(logger, "## (%d) No se pudo traer de SWAP para escribirle el resultado de la IO", pcb->PID);
        return false;
    }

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

        intentar_desuspender_procesos();
        return;
    }

    if (avisar_fin_de_io(pcb))
        return;

    if (cambiar_estado(pcb, LISTO) != 0)
    {
        log_error(logger, "No se pudo pasar el proceso %d a READY", pcb->PID);
        return;
    }

    notificar_planificador();
}
