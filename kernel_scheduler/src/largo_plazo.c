#include "largo_plazo.h"
#include "main.h"

#include <commons/collections/queue.h>

static t_queue *cola_ready = NULL;

void largo_plazo_init(void)
{
    if (cola_ready == NULL)
    {
        cola_ready = queue_create();
    }
}

void largo_plazo_ingresar_proceso(t_PCB *pcb)
{
    if (pcb == NULL)
        return;

    // Según el enunciado, el pase de NEW a READY es automático al inicio
    pcb->estado = LISTO;

    if (cola_ready == NULL)
        largo_plazo_init();

    queue_push(cola_ready, pcb);

    log_info(logger, "## (%d) Pasa del estado NEW al estado READY", pcb->PID);
}
