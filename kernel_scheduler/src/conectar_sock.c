#include "conectar_sock.h"
#include <stdlib.h>
#include <conexiones.h>

void *conectar_sock(void *fd_sock_ptr)
{
    int fd_sock = *(int *)fd_sock_ptr;

    log_info(logger, "## Conectado a servidor");

    if (realizar_handshake_cliente(fd_sock) == -1) {
        log_error(logger, "Handshake fallido con servidor");
        close(fd_sock);
        free(fd_sock_ptr);
        return NULL;
    }

    /* Handshake ok; cerrar conexión y liberar */
    close(fd_sock);
    free(fd_sock_ptr);
    return NULL;
}
