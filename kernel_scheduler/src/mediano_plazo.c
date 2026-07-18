#include "mediano_plazo.h"

static uint32_t tiempo_suspension_ms = 0;
static t_list *timers_suspension = NULL;
static pthread_mutex_t mutex_timers_suspension = PTHREAD_MUTEX_INITIALIZER;

typedef struct
{
    uint32_t pid;
    t_PCB *pcb;
    pthread_t timer;
    bool cancelado;
} t_timer_suspension;

static t_timer_suspension *quitar_timer_de_lista_por_pid(uint32_t pid)
{
    t_timer_suspension *timer_encontrado = NULL;

    pthread_mutex_lock(&mutex_timers_suspension);
    log_mutex_tomado(pid, "mutex_timers_suspension");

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

    log_mutex_liberado(pid, "mutex_timers_suspension");
    pthread_mutex_unlock(&mutex_timers_suspension);

    return timer_encontrado;
}

static void liberar_timer_suspension(t_timer_suspension *timer_suspension)
{
    if (timer_suspension == NULL)
        return;

    quitar_timer_de_lista_por_pid(timer_suspension->pid);
    free(timer_suspension);
}

static void *rutina_timer_suspension(void *arg)
{
    t_timer_suspension *timer_suspension = arg;

    usleep(tiempo_suspension_ms * 1000);

    pthread_mutex_lock(&mutex_timers_suspension);
    log_mutex_tomado(timer_suspension->pid, "mutex_timers_suspension");
    bool cancelado = timer_suspension->cancelado;
    log_mutex_liberado(timer_suspension->pid, "mutex_timers_suspension");
    pthread_mutex_unlock(&mutex_timers_suspension);

    if (!cancelado)
    {
        log_info(logger, "## (%d) Vencio el timer de suspension", timer_suspension->pid);

        if (timer_suspension->pcb != NULL && cambiar_estado(timer_suspension->pcb, SUSPENDIDO_BLOQUEADO) != 0)
        {
            log_error(logger, "No se pudo pasar el proceso %d a SUSP. BLOCK", timer_suspension->pid);
        }
    }

    liberar_timer_suspension(timer_suspension);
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
    timer_suspension->cancelado = false;

    pthread_mutex_lock(&mutex_timers_suspension);
    log_mutex_tomado(pcb->PID, "mutex_timers_suspension");
    list_add(timers_suspension, timer_suspension);
    log_mutex_liberado(pcb->PID, "mutex_timers_suspension");
    pthread_mutex_unlock(&mutex_timers_suspension);

    if (pthread_create(&timer_suspension->timer, NULL, rutina_timer_suspension, timer_suspension) != 0)
    {
        log_error(logger, "No se pudo crear el timer de suspension para el proceso %d", pcb->PID);
        pthread_mutex_lock(&mutex_timers_suspension);
        log_mutex_tomado(pcb->PID, "mutex_timers_suspension");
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
        log_mutex_liberado(pcb->PID, "mutex_timers_suspension");
        pthread_mutex_unlock(&mutex_timers_suspension);
        free(timer_suspension);
        return;
    }

    pthread_detach(timer_suspension->timer);

    log_info(logger, "## (%d) Se creo el timer de suspension", pcb->PID);
}

void eliminar_timer_suspension(t_PCB *pcb)
{
    if (pcb == NULL || timers_suspension == NULL)
        return;

    t_timer_suspension *timer_suspension = quitar_timer_de_lista_por_pid(pcb->PID);
    if (timer_suspension != NULL)
    {
        timer_suspension->cancelado = true;
        log_info(logger, "## (%d) Se elimino el timer de suspension", pcb->PID);
    }
}

void intentar_desuspender_procesos(void)
{
    // TODO (Fase 7): recorrer SUSPENDIDO_LISTO ordenado por prioridad (y antigüedad a
    // igual prioridad), preguntarle a Kernel Memory si cada uno entra sin compactar y
    // pasar a READY los que entren.
    log_debug(logger, "Se liberó memoria: todavía no está implementada la des-suspensión");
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
        }
        return;
    }

    eliminar_timer_suspension(pcb);

    if (cambiar_estado(pcb, LISTO) != 0)
    {
        log_error(logger, "No se pudo pasar el proceso %d a READY", pcb->PID);
    }
}
