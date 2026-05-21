#include "atender_sock.h"
#include <stdlib.h>
#include <string.h>
#include <conexiones.h>
#include <mensajes.h>
#include <structs.h>

void *atender_sock(void *fd_conexion_ptr)
{
    int fd_conexion = *((int *)fd_conexion_ptr);
    free(fd_conexion_ptr);

    if (procesar_handshake_servidor(fd_conexion) == -1)
    {
        close(fd_conexion);
        return NULL;
    }

    t_paquete *paquete;
    while ((paquete = recibir_paquete_socket(fd_conexion)) != NULL)
    {
        switch (paquete->codigo_operacion)
        {
        case OP_FETCH_INSTRUCCION:
        {
            uint32_t pid, pc;
            memcpy(&pid, paquete->buffer->stream, sizeof(uint32_t));
            memcpy(&pc, (char *)paquete->buffer->stream + sizeof(uint32_t), sizeof(uint32_t));

            log_info(logger, "## PID: %u - Obtener instruccion: %u - Instruccion: NOOP", pid, pc);

            // Respuesta stub: devuelve "NOOP" hasta que el compañero implemente la lógica real
            const char *instruccion_stub = "NOOP";
            uint32_t len = strlen(instruccion_stub);

            t_paquete *respuesta = malloc(sizeof(t_paquete));
            respuesta->codigo_operacion = OP_RESPUESTA_INSTRUCCION;
            respuesta->buffer = malloc(sizeof(t_buffer));
            respuesta->buffer->size = sizeof(uint32_t) + len;
            respuesta->buffer->stream = malloc(respuesta->buffer->size);

            memcpy(respuesta->buffer->stream, &len, sizeof(uint32_t));
            memcpy((char *)respuesta->buffer->stream + sizeof(uint32_t), instruccion_stub, len);

            enviar_paquete(fd_conexion, respuesta);
            eliminar_paquete(respuesta);
            break;
        }

        default:
            log_warning(logger, "Operacion no implementada: %d", paquete->codigo_operacion);
            break;
        }

        eliminar_paquete(paquete);
    }

    close(fd_conexion);

    return NULL;
}
