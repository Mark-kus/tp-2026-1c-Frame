#include "contexto.h"

// Pide a kernel_memory los registros del proceso con el PID dado.
// Protocolo: envía [uint32_t PID] con OP_SOLICITAR_CONTEXTO,
//            recibe [sizeof(t_registros) bytes] con OP_OK.
// Inicialización lazy: si es la primera vez que se pide ese PID,
// kernel_memory responde con registros en cero.
// Retorna 0 en éxito, -1 en error.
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

    if (respuesta->buffer->size < sizeof(t_registros))
    {
        log_error(logger, "## PID: %u - Payload de contexto demasiado pequeño (%u bytes)", pid, respuesta->buffer->size);
        eliminar_paquete(respuesta);
        return -1;
    }

    memcpy(&pcb->registros, respuesta->buffer->stream, sizeof(t_registros));
    eliminar_paquete(respuesta);

    log_info(logger, "## PID: %u - Contexto recibido (PC=%u)", pid, pcb->registros.PC);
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
