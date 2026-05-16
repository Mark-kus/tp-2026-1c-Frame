#include "structs.h"

// Este archivo contiene implementaciones utilitarias para estructuras del sistema

t_PCB *pcb_create(uint32_t pid, uint32_t prioridad_original, const char *path_instrucciones)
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

void pcb_destroy(t_PCB *pcb)
{
    if (pcb == NULL)
        return;
    if (pcb->path_instrucciones)
        free(pcb->path_instrucciones);
    free(pcb);
}
