#include "atender_scheduler.h"

void *atender_scheduler(void *fd_conexion_ptr)
{
    int fd_conexion = *((int *)fd_conexion_ptr);
    free(fd_conexion_ptr);

    while (1)
    {
        t_paquete *paquete = recibir_paquete_socket(fd_conexion);

        if (paquete == NULL)
            break;

        switch (paquete->codigo_operacion)
        {
        case OP_MEMORY_READ:
        case OP_MEMORY_WRITE:
            if (enviar_ok_memoria(fd_conexion) <= 0)
            {
                log_error(logger,
                          "No se pudo responder OK al Kernel");

                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            break;

        default:

            log_error(logger,
                      "Kernel envió opcode inválido: %d",
                      paquete->codigo_operacion);

            eliminar_paquete(paquete);
            close(fd_conexion);
            return NULL;
        }

        eliminar_paquete(paquete);
    }

    close(fd_conexion);
    return NULL;
}
