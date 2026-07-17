#include "conectar_sock.h"
#include <structs.h>

void *conectar_sock(void *fd_sock_ptr)
{
    int fd_sock = *(int *)fd_sock_ptr;

    log_info(logger, "## Conectado a servidor");

    if (_realizar_handshake_cliente(fd_sock, ROLE_KERNEL_SCHEDULER) == -1) {
        log_error(logger, "Handshake fallido con servidor");
        close(fd_sock);
        free(fd_sock_ptr);
        return NULL;
    }

    // Handshake OK — la conexión queda abierta.
    // kernel_memory la usa para mandarnos OP_INFORMAR_TAMANIO cuando un stick se registra.
    // TODO: agregar loop de escucha para procesar mensajes de KM.
    free(fd_sock_ptr);
    return NULL;
}
