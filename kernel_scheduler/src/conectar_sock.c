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

    // Handshake OK: a partir de acá km_solicitar() puede usar esta conexión, y
    // quien esté esperando en km_cliente_esperar_listo() se destraba.
    km_cliente_init(fd_sock);

    // TODO (Fase 6): kernel_memory manda OP_INFORMAR_TAMANIO / OP_INFORMAR_CORRUPCION
    // sin que se los pidan. Van a ir por una segunda conexión dedicada a eventos,
    // para no mezclarlos con las respuestas de los pedidos que se leen acá.
    free(fd_sock_ptr);
    return NULL;
}
