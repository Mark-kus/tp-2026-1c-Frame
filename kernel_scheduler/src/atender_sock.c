#include "atender_sock.h"
#include <stdlib.h>
#include <conexiones.h>

void *atender_sock(void *fd_conexion_ptr)
{
    int fd_conexion = *((int *)fd_conexion_ptr);
    free(fd_conexion_ptr);

    log_info(logger, "## Cliente conectado al scheduler");
    procesar_handshake_servidor(fd_conexion);

    return NULL;
}