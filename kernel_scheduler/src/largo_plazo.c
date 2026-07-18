#include "largo_plazo.h"

static t_PCB *pcb_create(uint32_t pid, uint32_t prioridad_original, const char *path_instrucciones)
{
    t_PCB *pcb = malloc(sizeof(t_PCB));
    if (pcb == NULL)
        return NULL;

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

bool admitir_proceso(t_PCB *pcb)
{
    if (pcb == NULL)
        return false;

    // Sin este aviso Kernel Memory no tiene el pseudocodigo del proceso, y todos
    // los fetch de la CPU le van a devolver instrucciones vacias.
    if (!km_crear_proceso(pcb->PID, pcb->prioridad_original, pcb->path_instrucciones))
    {
        log_error(logger, "Kernel Memory rechazó la creación del proceso %d", pcb->PID);
        cambiar_estado(pcb, TERMINADO);
        return false;
    }

    pasar_nuevo_a_listo(pcb);
    return true;
}
