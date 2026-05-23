#include "mediano_plazo.h"
#include "main.h"

static uint32_t tiempo_suspension_ms = 0;

void mediano_plazo_init(t_config *config)
{
    if (config == NULL)
    {
        log_error(logger, "No se pudo inicializar mediano plazo: config nulo");
        return;
    }

    tiempo_suspension_ms = (uint32_t)config_get_int_value(config, "SUSPENSION_TIMEOUT");
    log_info(logger, "Mediano plazo inicializado con SUSPENSION_TIMEOUT = %u ms", tiempo_suspension_ms);
}

void bloquear_proceso(t_PCB *pcb)
{
    if (pcb == NULL)
        return;

    if (cambiar_estado(pcb, BLOQUEADO) != 0)
    {
        log_error(logger, "No se pudo pasar el proceso %d a BLOCK", pcb->PID);
    }
}
