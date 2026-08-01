#include "largo_plazo.h"

static uint32_t proximo_pid = 1;
static pthread_mutex_t mutex_pid = PTHREAD_MUTEX_INITIALIZER;

uint32_t siguiente_pid(void)
{
    pthread_mutex_lock(&mutex_pid);
    uint32_t pid = proximo_pid++;
    pthread_mutex_unlock(&mutex_pid);
    return pid;
}

static t_PCB *pcb_create(uint32_t pid, uint32_t prioridad_original, const char *path_instrucciones)
{
    t_PCB *pcb = malloc(sizeof(t_PCB));
    if (pcb == NULL)
        return NULL;

    memset(pcb, 0, sizeof(t_PCB));

    pcb->PID = pid;
    pcb->prioridad_original = prioridad_original;
    pcb->prioridad_heredada = prioridad_original;
    pcb->estado = NUEVO;
    memset(&pcb->registros, 0, sizeof(t_registros));
    if (path_instrucciones != NULL)
        pcb->path_instrucciones = strdup(path_instrucciones);
    else
        pcb->path_instrucciones = NULL;

    return pcb;
}

static void pcb_destroy(t_PCB *pcb)
{
    if (pcb == NULL)
        return;

    if (pcb->path_instrucciones)
        free(pcb->path_instrucciones);

    free(pcb);
}

t_PCB *crear_proceso(uint32_t pid, uint32_t prioridad_original, const char *path_instrucciones)
{
    t_PCB *pcb = pcb_create(pid, prioridad_original, path_instrucciones);
    if (pcb == NULL)
        return NULL;

    if (agregar_proceso_a_estado(NUEVO, pcb) != 0)
    {
        log_error(logger, "No se pudo registrar el proceso %d en NEW", pcb->PID);
        pcb_destroy(pcb);
        return NULL;
    }

    log_info(logger, "## (%d) Se crea el proceso - Estado: NEW", pcb->PID);
    return pcb;
}

void pasar_nuevo_a_listo(t_PCB *pcb)
{
    if (pcb == NULL)
        return;

    if (cambiar_estado(pcb, LISTO) != 0)
    {
        log_error(logger, "No se pudo pasar el proceso %d de NEW a READY", pcb->PID);
    }
}

void manejar_bsod(uint32_t fd_stick_caido)
{
    log_error(logger, "## BSOD - Se detectó corrupción de memoria (stick fd=%u). Finalizando todos los procesos.",
              fd_stick_caido);

    pausar_planificacion();

    interrumpir_todas_las_cpus();

    t_estado_proceso estados[] = {NUEVO, LISTO, EJECUTANDO, BLOQUEADO,
                                  SUSPENDIDO_LISTO, SUSPENDIDO_BLOQUEADO};
    t_list *a_finalizar = list_create();

    bloquear_listado_procesos();
    for (size_t i = 0; i < sizeof(estados) / sizeof(estados[0]); i++)
    {
        t_list *lista = obtener_lista_por_estado(estados[i]);
        for (int j = 0; j < list_size(lista); j++)
            list_add(a_finalizar, list_get(lista, j));
    }
    desbloquear_listado_procesos();

    for (int i = 0; i < list_size(a_finalizar); i++)
    {
        t_PCB *pcb = list_get(a_finalizar, i);

        eliminar_timer_suspension(pcb);
        cambiar_estado(pcb, TERMINADO);

        log_info(logger, "## (%d) finalizó su ejecución con motivo de BSOD", pcb->PID);
    }

    int cantidad_finalizados = list_size(a_finalizar);
    list_destroy(a_finalizar);

    log_error(logger, "## BSOD - Se finalizaron %d procesos. El módulo termina.", cantidad_finalizados);

    log_destroy(logger);
    exit(EXIT_FAILURE);
}

void finalizar_proceso(t_PCB *pcb, const char *motivo)
{
    if (pcb == NULL)
        return;

    eliminar_timer_suspension(pcb);

    if (cambiar_estado(pcb, TERMINADO) != 0)
        log_error(logger, "No se pudo pasar el proceso %d a TERMINATED", pcb->PID);

    log_info(logger, "## (%d) finalizó su ejecución con motivo de %s", pcb->PID, motivo);

    t_list *habilitados = mutex_liberar_todos_de(pcb);
    for (int i = 0; i < list_size(habilitados); i++)
        desbloquear_proceso(list_get(habilitados, i));
    list_destroy(habilitados);

    km_finalizar_proceso(pcb->PID);

    intentar_desuspender_procesos();
    notificar_planificador();
}

bool admitir_proceso(t_PCB *pcb)
{
    if (pcb == NULL)
        return false;

    if (!km_crear_proceso(pcb->PID, pcb->prioridad_original, pcb->path_instrucciones))
    {
        log_error(logger, "Kernel Memory rechazó la creación del proceso %d", pcb->PID);
        cambiar_estado(pcb, TERMINADO);
        return false;
    }

    pasar_nuevo_a_listo(pcb);
    return true;
}
