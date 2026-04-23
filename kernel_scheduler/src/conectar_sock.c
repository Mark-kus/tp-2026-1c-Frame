#include "conectar_sock.h"
#include <stdlib.h>
#include <conexiones.h>

void *conectar_sock(void *fd_sock_ptr)
{
    int fd_sock = *(int *)fd_sock_ptr;

    log_info(logger, "## Conectado a servidor");

    realizar_handshake_cliente(fd_sock);

    liberar_conexion(fd_sock);
    free(fd_sock_ptr);
    return NULL;
}
