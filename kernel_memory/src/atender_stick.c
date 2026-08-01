#include "atender_stick.h"

void *atender_stick(void *arg)
{
    t_stick_args *args = arg;

    int fd = args->fd;

    char ip[INET_ADDRSTRLEN];
    snprintf(ip, sizeof(ip), "%s", args->ip);

    free(args);

    while (1)
    {
        t_paquete *paquete = recibir_paquete_socket(fd);

        if (paquete == NULL)
        {

            eliminar_stick_por_fd(tabla_de_sticks, fd);

            wait_fd_scheduler();

            if (fd_scheduler < 0)
            {
                log_warning(logger, "Se cayó un stick pero el Scheduler no está conectado; no se informa la corrupción");
            }
            else
            {

                uint32_t *fd_caido = malloc(sizeof(uint32_t));
                *fd_caido = (uint32_t)fd;
                enviar_y_eliminar_paquete(fd_scheduler, OP_INFORMAR_CORRUPCION, fd_caido, sizeof(uint32_t));
            }

            signal_fd_scheduler();
            break;
        }

        t_stick *stick_actual = buscar_stick_por_fd(tabla_de_sticks, fd);
        if (stick_actual != NULL && depositar_respuesta_stick(stick_actual, paquete))
            continue;

        switch (paquete->codigo_operacion)
        {
        case OP_AGREGAR_STICK:
            if (paquete == NULL)
            {
                log_error(logger, "Paquete de fetch inválido");
                break;
            }

            uint32_t tamanio_memoria;

            if (paquete->buffer->size < sizeof(uint32_t) * 2)
            {
                log_error(logger, "OP_AGREGAR_STICK truncado: se esperaba [tamanio][puerto]");
                break;
            }

            memcpy(&tamanio_memoria, paquete->buffer->stream, sizeof(uint32_t));

            uint32_t puerto_escucha;
            memcpy(&puerto_escucha, (char *)paquete->buffer->stream + sizeof(uint32_t), sizeof(uint32_t));

            agregar_stick(tabla_de_sticks, ip, (uint16_t)puerto_escucha, tamanio_memoria, fd);

            log_info(logger, "## Memory Stick de %u bytes Conectada", tamanio_memoria);

            enviar_ok_memoria(fd);

            uint32_t *memoria_total = malloc(sizeof(uint32_t));
            if (memoria_total == NULL)
            {
                abort();
            }

            calcular_memoria_total(tabla_de_sticks, memoria_total);

            wait_fd_scheduler();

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
