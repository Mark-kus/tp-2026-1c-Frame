#include "contexto.h"
#include <string.h>

int solicitar_contexto(int fd_memory, uint32_t pid, t_PCB *pcb)
{
    uint32_t *stream = malloc(sizeof(uint32_t));
    if (stream == NULL)
    {
        log_error(logger, "## PID: %u - Error al alocar stream para solicitar contexto", pid);
        return -1;
    }
    *stream = pid;

    if (enviar_y_eliminar_paquete(fd_memory, OP_SOLICITAR_CONTEXTO, stream, sizeof(uint32_t)) == -1)
    {
        log_error(logger, "## PID: %u - Error al enviar OP_SOLICITAR_CONTEXTO", pid);
        return -1;
    }

    t_paquete *respuesta = recibir_paquete_socket(fd_memory);
    if (respuesta == NULL)
    {
        log_error(logger, "## PID: %u - Error al recibir contexto de kernel_memory", pid);
        return -1;
    }

    if (respuesta->codigo_operacion != OP_OK)
    {
        log_error(logger, "## PID: %u - Opcode inesperado al recibir contexto: %d", pid, respuesta->codigo_operacion);
        eliminar_paquete(respuesta);
        return -1;
    }

    uint32_t size_minimo = sizeof(t_registros) + sizeof(uint32_t);
    if (respuesta->buffer->size < size_minimo)
    {
        log_error(logger, "## PID: %u - Payload de contexto demasiado pequeño (%u bytes)", pid, respuesta->buffer->size);
        eliminar_paquete(respuesta);
        return -1;
    }

    char *cursor = respuesta->buffer->stream;
    memcpy(&pcb->registros, cursor, sizeof(t_registros));
    cursor += sizeof(t_registros);

    uint32_t cantidad = 0;
    memcpy(&cantidad, cursor, sizeof(uint32_t));
    cursor += sizeof(uint32_t);

    uint32_t size_esperado = size_minimo + cantidad * sizeof(t_segmento);
    if (respuesta->buffer->size < size_esperado)
    {
        log_error(logger, "## PID: %u - Payload de contexto trunco (esperaba %u, llegó %u)",
                  pid, size_esperado, respuesta->buffer->size);
        eliminar_paquete(respuesta);
        return -1;
    }

    if (pcb->tabla_segmentos.entradas != NULL)
        free(pcb->tabla_segmentos.entradas);
    pcb->tabla_segmentos.entradas = NULL;
    pcb->tabla_segmentos.cantidad = cantidad;

    if (cantidad > 0)
    {
        pcb->tabla_segmentos.entradas = malloc(cantidad * sizeof(t_segmento));
        if (pcb->tabla_segmentos.entradas == NULL)
        {
            log_error(logger, "## PID: %u - Error al alocar tabla de segmentos", pid);
            eliminar_paquete(respuesta);
            return -1;
        }
        memcpy(pcb->tabla_segmentos.entradas, cursor, cantidad * sizeof(t_segmento));
    }

    eliminar_paquete(respuesta);

    log_info(logger, "## PID: %u - Contexto recibido (PC=%u, segmentos=%u)",
             pid, pcb->registros.PC, cantidad);
    return 0;
}

int guardar_contexto(int fd_memory, t_PCB *pcb)
{
    uint32_t size = sizeof(uint32_t) + sizeof(t_registros);
    void *stream = malloc(size);
    if (stream == NULL)
    {
        log_error(logger, "## PID: %u - Error al alocar stream para guardar contexto", pcb->PID);
        return -1;
    }

    memcpy(stream, &pcb->PID, sizeof(uint32_t));
    memcpy((char *)stream + sizeof(uint32_t), &pcb->registros, sizeof(t_registros));

    if (enviar_y_eliminar_paquete(fd_memory, OP_GUARDAR_CONTEXTO, stream, size) == -1)
    {
        log_error(logger, "## PID: %u - Error al enviar OP_GUARDAR_CONTEXTO", pcb->PID);
        return -1;
    }

    t_paquete *respuesta = recibir_paquete_socket(fd_memory);
    if (respuesta == NULL)
    {
        log_error(logger, "## PID: %u - Error al recibir confirmación de contexto guardado", pcb->PID);
        return -1;
    }

    if (respuesta->codigo_operacion != OP_OK)
    {
        log_error(logger, "## PID: %u - Opcode inesperado al guardar contexto: %d", pcb->PID, respuesta->codigo_operacion);
        eliminar_paquete(respuesta);
        return -1;
    }

    eliminar_paquete(respuesta);

    log_debug(logger, "## PID: %u - Contexto guardado (PC=%u)", pcb->PID, pcb->registros.PC);
    return 0;
}

void devolver_proceso_al_scheduler(int fd_scheduler, uint32_t pid, t_motivo_retorno motivo)
{
    op_code codigo;
    switch (motivo)
    {
    case MOTIVO_SEG_FAULT:
    case MOTIVO_ERROR:
        codigo = CPU_FINISH;
        break;
    case MOTIVO_QUANTUM:
    default:
        codigo = CHECK_INTERRUPT;
        break;
    }

    uint32_t size = sizeof(uint32_t) * 2;
    void *stream = malloc(size);
    if (stream == NULL)
    {
        log_error(logger, "## PID: %u - Error al alocar stream para devolver al scheduler", pid);
        return;
    }

    uint32_t motivo_serializado = (uint32_t)motivo;
    memcpy(stream, &pid, sizeof(uint32_t));
    memcpy((char *)stream + sizeof(uint32_t), &motivo_serializado, sizeof(uint32_t));

    if (enviar_y_eliminar_paquete(fd_scheduler, codigo, stream, size) == -1)
        log_error(logger, "## PID: %u - Error al notificar fin de ejecución al scheduler", pid);
    else
        log_info(logger, "## PID: %u - Devuelto al scheduler (motivo=%d)", pid, motivo);
}
