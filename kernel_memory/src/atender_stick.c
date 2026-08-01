#include "atender_stick.h"

void *atender_stick(void *arg)
{
    t_stick_args *args = arg;

    int fd = args->fd;

    // args->puerto (el efímero que devolvió el accept) se descarta a propósito: el puerto
    // que sirve es el de ESCUCHA, y lo manda el stick dentro de OP_AGREGAR_STICK.

    // La IP se COPIA a un buffer propio. `args->ip` es un array declarado dentro de
    // t_stick_args, no un puntero independiente: quedarse con `char *ip = args->ip` y
    // despues hacer free(args) dejaba el puntero colgando, y mas abajo agregar_stick()
    // hacia string_duplicate() sobre memoria ya liberada. Resultado: la IP registrada
    // de cada Memory Stick era basura, y es la que sale en todos los logs de error de
    // lectura/escritura de sticks.
    char ip[INET_ADDRSTRLEN];
    snprintf(ip, sizeof(ip), "%s", args->ip);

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

        // Este hilo es el UNICO que lee el socket del stick. Si hay una operacion de
        // memoria en curso (compactacion, suspension), la respuesta es para el hilo que
        // la pidio: se la deposita y este hilo sigue leyendo. Sin esto, los dos hilos
        // competian por el socket y este se quedaba con la respuesta del otro.
        t_stick *stick_actual = buscar_stick_por_fd(tabla_de_sticks, fd);
        if (stick_actual != NULL && depositar_respuesta_stick(stick_actual, paquete))
            continue; // el paquete ahora es del que lo estaba esperando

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

            // El puerto de ESCUCHA lo informa el stick en este mismo mensaje. `puerto`
            // (el que trajo el accept) es el efímero de origen de su conexión saliente y
            // no sirve para que las CPUs se conecten: es un puerto distinto en cada
            // corrida y nadie escucha ahí.
            uint32_t puerto_escucha;
            memcpy(&puerto_escucha, (char *)paquete->buffer->stream + sizeof(uint32_t), sizeof(uint32_t));

            agregar_stick(tabla_de_sticks, ip, (uint16_t)puerto_escucha, tamanio_memoria, fd);

            // Log obligatorio: recién acá se sabe el tamaño, que el stick informa en
            // este mismo mensaje. En el accept() todavía no se conoce.
            log_info(logger, "## Memory Stick de %u bytes Conectada", tamanio_memoria);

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