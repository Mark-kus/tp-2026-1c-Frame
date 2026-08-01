#include "conectar_sock.h"
#include <structs.h>

void *conectar_sock(void *fd_sock_ptr)
{
    int fd_sock = *(int *)fd_sock_ptr;

    log_info(logger, "## Conectado a servidor");

    if (_realizar_handshake_cliente(fd_sock, ROLE_KERNEL_SCHEDULER) == -1)
    {
        log_error(logger, "Handshake fallido con servidor");
        close(fd_sock);
        free(fd_sock_ptr);
        return NULL;
    }

    km_cliente_init(fd_sock);

    free(fd_sock_ptr);
    return NULL;
}

void *escuchar_eventos_memoria(void *fd_sock_ptr)
{
    int fd_sock = *(int *)fd_sock_ptr;
    free(fd_sock_ptr);

    if (_realizar_handshake_cliente(fd_sock, ROLE_KERNEL_SCHEDULER_EVENTOS) == -1)
    {
        log_error(logger, "Handshake fallido en el canal de eventos con Kernel Memory");
        close(fd_sock);
        return NULL;
    }

    log_info(logger, "## Canal de eventos con Kernel Memory listo");

    t_paquete *paquete;
    while ((paquete = recibir_paquete_socket(fd_sock)) != NULL)
    {
        switch (paquete->codigo_operacion)
        {
        case OP_INFORMAR_TAMANIO:
        {
            uint32_t memoria_total = 0;
            if (paquete->buffer->size >= sizeof(uint32_t))
                memcpy(&memoria_total, paquete->buffer->stream, sizeof(uint32_t));

            log_info(logger, "## Kernel Memory informó memoria total: %u bytes", memoria_total);

            intentar_desuspender_procesos();
            break;
        }

        case OP_INFORMAR_CORRUPCION:
        {
            uint32_t fd_stick = 0;
            if (paquete->buffer->size >= sizeof(uint32_t))
                memcpy(&fd_stick, paquete->buffer->stream, sizeof(uint32_t));

            eliminar_paquete(paquete);
            manejar_bsod(fd_stick);
            return NULL;
        }

        default:
            log_warning(logger, "Aviso desconocido de Kernel Memory por el canal de eventos: %d",
                        paquete->codigo_operacion);
            break;
        }

        eliminar_paquete(paquete);
    }

    log_error(logger, "Se cortó el canal de eventos con Kernel Memory");
    close(fd_sock);
    return NULL;
}
