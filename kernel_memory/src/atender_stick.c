#include "atender_stick.h"

void *atender_stick(void *arg)
{
    t_stick_args *args = arg;

    int fd = args->fd;
    char *ip = args->ip;
    uint16_t puerto = args->puerto;

    free(args);

    while (1)
    {
        t_paquete *paquete = recibir_paquete_socket(fd);

        if (paquete == NULL)
        {
            // Un stick se dio de baja
            eliminar_stick_por_fd(sticks_conectados, fd);

            // Informar Scheduler
            if (fd_scheduler < 0)
            {
                abort();
            }

            wait_fd_scheduler();

            enviar_y_eliminar_paquete(fd_scheduler, OP_INFORMAR_CORRUPCION, NULL, 0);

            signal_fd_scheduler();
            break;
        }

        switch (paquete->codigo_operacion)
        {
        case OP_AGREGAR_STICK:
            if (paquete == NULL)
            {
                log_error(logger, "Paquete de fetch inválido");
                break;
            }

            uint32_t tamanio_memoria;

            memcpy(&tamanio_memoria, paquete->buffer->stream, sizeof(uint32_t));

            agregar_stick(sticks_conectados, ip, puerto, tamanio_memoria, fd);
            enviar_ok_memoria(fd);

            // Informar Scheduler
            if (fd_scheduler < 0)
            {
                abort();
            }

            uint32_t *memoria_total = malloc(sizeof(uint32_t));
            if (memoria_total == NULL)
            {
                abort();
            }

            calcular_memoria_total(sticks_conectados, memoria_total);

            wait_fd_scheduler();

            enviar_y_eliminar_paquete(
                fd_scheduler,
                OP_INFORMAR_TAMANIO,
                memoria_total,
                sizeof(uint32_t));

            signal_fd_scheduler();

            break;

        default:

            log_warning(logger,
                        "Memory Stick envió opcode no implementado: %d",
                        paquete->codigo_operacion);

            break;
        }

        eliminar_paquete(paquete);
    }

    close(fd);
    return NULL;
}