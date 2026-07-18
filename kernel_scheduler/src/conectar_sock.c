#include "conectar_sock.h"
#include <structs.h>

int fd_kernel_memory = -1;
pthread_mutex_t mutex_kernel_memory = PTHREAD_MUTEX_INITIALIZER;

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

    // Handshake OK — la conexión queda abierta y se expone global (ver
    // comentario en el header) para que las syscalls que necesiten hablar
    // con Kernel Memory (crear/eliminar segmento, leer/escribir memoria)
    // puedan usarla, tomando mutex_kernel_memory primero.
    // kernel_memory también la usa para mandarnos OP_INFORMAR_TAMANIO cuando
    // un stick se registra.
    // TODO: agregar loop de escucha para procesar mensajes push de KM.
    fd_kernel_memory = fd_sock;

    free(fd_sock_ptr);
    return NULL;
}
