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
            break;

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

            agregar_elemento(sticks_conectados, ip, puerto, tamanio_memoria, fd);
            enviar_ok_memoria(fd);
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