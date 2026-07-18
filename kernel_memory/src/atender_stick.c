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
            eliminar_stick_por_fd(tabla_de_sticks, fd);

            wait_fd_scheduler();

            // Que el Scheduler todavia no este conectado no justifica matar a Kernel
            // Memory: se loguea y se sigue. Antes esto era un abort().
            if (fd_scheduler < 0)
            {
                log_warning(logger, "Se cayó un stick pero el Scheduler no está conectado; no se informa la corrupción");
            }
            else
            {
                // Se manda el fd del stick caido como payload: ademas de darle algo util
                // que loguear al BSOD del Scheduler, evita mandar un paquete de tamaño 0.
                uint32_t *fd_caido = malloc(sizeof(uint32_t));
                *fd_caido = (uint32_t)fd;
                enviar_y_eliminar_paquete(fd_scheduler, OP_INFORMAR_CORRUPCION, fd_caido, sizeof(uint32_t));
            }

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

            agregar_stick(tabla_de_sticks, ip, puerto, tamanio_memoria, fd);
            enviar_ok_memoria(fd);

            uint32_t *memoria_total = malloc(sizeof(uint32_t));
            if (memoria_total == NULL)
            {
                abort();
            }

            calcular_memoria_total(tabla_de_sticks, memoria_total);

            wait_fd_scheduler();

            // Un stick puede registrarse antes de que el Scheduler levante: en un TP
            // sobre memoria hot-plug ese orden no se puede exigir. Antes esto abortaba
            // Kernel Memory entero.
            if (fd_scheduler < 0)
            {
                log_warning(logger, "Stick registrado (memoria total %u) pero el Scheduler no está conectado todavía",
                            *memoria_total);
                free(memoria_total);
            }
            else
            {
                enviar_y_eliminar_paquete(
                    fd_scheduler,
                    OP_INFORMAR_TAMANIO,
                    memoria_total,
                    sizeof(uint32_t));
            }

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