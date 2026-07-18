#include "conectar_sock.h"
#include <stdlib.h>
#include <string.h>
#include <conexiones.h>
#include <mensajes.h>

int identificarse_ante_scheduler(int fd, const char *id_cpu)
{
    if (id_cpu == NULL)
        return -1;

    uint32_t largo = strlen(id_cpu);
    uint32_t size = sizeof(uint32_t) + largo;

    void *stream = malloc(size);
    if (stream == NULL)
        return -1;

    memcpy(stream, &largo, sizeof(uint32_t));
    memcpy((char *)stream + sizeof(uint32_t), id_cpu, largo);

    return enviar_y_eliminar_paquete(fd, OP_IDENTIFICAR_CPU, stream, size) == -1 ? -1 : 0;
}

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

    close(fd_sock);
    free(fd_sock_ptr);
    return NULL;
}
