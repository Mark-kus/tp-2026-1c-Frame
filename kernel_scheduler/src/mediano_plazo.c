#include "mediano_plazo.h"
#include "main.h"

void bloquear_proceso(t_PCB *pcb)
{
    if (pcb == NULL)
        return;

    if (cambiar_estado(pcb, BLOQUEADO) != 0)
    {
        log_error(logger, "No se pudo pasar el proceso %d a BLOCK", pcb->PID);
    }
}
