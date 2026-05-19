#include "atender_sock.h"
#include <stdlib.h>
#include <conexiones.h>
#include <mensajes.h>

static int enviar_ok_memoria(int fd_conexion)
{
    t_paquete paquete_respuesta;
    t_buffer buffer_respuesta;
    int resultado = 0;

    paquete_respuesta.codigo_operacion = OP_OK;
    paquete_respuesta.buffer = &buffer_respuesta;
    paquete_respuesta.buffer->size = sizeof(int);
    paquete_respuesta.buffer->stream = &resultado;

    return enviar_paquete(fd_conexion, &paquete_respuesta);
}

void *atender_sock(void *fd_conexion_ptr)
{
    int fd_conexion = *((int *)fd_conexion_ptr);
    free(fd_conexion_ptr);

    if (procesar_handshake_servidor(fd_conexion) == -1)
    {
        close(fd_conexion);
        return NULL;
    }

    while (1)
    {
        t_paquete *paquete = recibir_paquete_socket(fd_conexion);
        if (paquete == NULL)
        {
            break;
        }

        switch (paquete->codigo_operacion)
        {
        case OP_MEMORY_READ:
            log_info(logger, "## Recibido pedido de lectura de memoria");
        case OP_MEMORY_WRITE:
            log_info(logger, "## Recibido pedido de escritura de memoria");
        case OP_MEMORY_CREATE_SEGMENT:
            log_info(logger, "## Recibido pedido de creación de segmento de memoria");
            // Solo se responde con OK por ahora, la lógica para cada uno se implementará después
            if (enviar_ok_memoria(fd_conexion) <= 0)
            {
                log_error(logger, "No se pudo responder OK al pedido de memoria");
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }
            break;

        default:
            log_error(logger, "Opcode de memoria no soportado: %d", paquete->codigo_operacion);
            eliminar_paquete(paquete);
            close(fd_conexion);
            return NULL;
        }

        eliminar_paquete(paquete);
    }

    close(fd_conexion);

    return NULL;
}
