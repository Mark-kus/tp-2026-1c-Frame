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
        {
            if (enviar_ok_memoria(fd_conexion) <= 0)
            {
                log_error(logger,
                          "No se pudo responder OK al Kernel");

                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            break;
        }

        case OP_CREAR_SEGMENTO:
        {
            uint32_t pid;
            uint32_t sid;
            uint32_t tamanio_solicitado;

            int offset = 0;

            memcpy(&pid, paquete->buffer->stream + offset, sizeof(uint32_t));
            offset += sizeof(uint32_t);

            memcpy(&sid, paquete->buffer->stream + offset, sizeof(uint32_t));
            offset += sizeof(uint32_t);

            memcpy(&tamanio_solicitado, paquete->buffer->stream + offset, sizeof(uint32_t));

            // Obtener tamanio de memoria total de los sticks
            uint32_t *memoria_total = malloc(sizeof(uint32_t));
            if (memoria_total == NULL)
            {
                abort();
            }
            calcular_memoria_total(tabla_de_sticks, memoria_total);

            // Validar maximo espacio de segmento
            if (tamanio_solicitado > TAM_MAX_SEGMENTO)
            {
                log_error(logger, "Tamaño de segmento excede el máximo permitido");
                enviar_error_memoria(fd_conexion);
                continue;
            }
            // Validar que haya espacio suficiente en la memoria total
            if (tamanio_solicitado > *memoria_total)
            {
                log_error(logger, "No hay suficiente espacio en la memoria total");
                enviar_error_memoria(fd_conexion);
                continue;
            }

            int base_encontrada = buscar_base_libre(tabla_de_segmentos, tamanio_solicitado, *memoria_total, ALLOCATION_STRATEGY);

            // Si encontró lugar (!= -1) crea el segmento
            if (base_encontrada != -1)
            {
                agregar_segmento(tabla_de_segmentos, pid, sid, base_encontrada, tamanio_solicitado);
                enviar_ok_memoria(fd_conexion);
                continue;
            }

            // Si no se encontró, hay que compactar
            log_error(logger, "No se encontró espacio libre, es necesario compactar la memoria");
            enviar_y_eliminar_paquete(fd_conexion, OP_INFORMAR_COMPACTACION, NULL, 0);

            t_paquete *respuesta_compactacion = recibir_paquete_socket(fd_conexion);
            if (respuesta_compactacion == NULL || respuesta_compactacion->codigo_operacion != OP_OK)
            {
                log_error(logger, "Error al recibir respuesta de compactación");
                eliminar_paquete(respuesta_compactacion);
                close(fd_conexion);
                return NULL;
            }

            compactar_memoria(tabla_de_segmentos, tabla_de_sticks, mover_segmento_en_stick);

            // Intentar nuevamente buscar base libre después de compactar
            base_encontrada = buscar_base_libre(tabla_de_segmentos, tamanio_solicitado, *memoria_total, ALLOCATION_STRATEGY);
            if (base_encontrada != -1)
            {
                agregar_segmento(tabla_de_segmentos, pid, sid, base_encontrada, tamanio_solicitado);
                enviar_ok_memoria(fd_conexion);
            }
            else
            {
                log_error(logger, "No se pudo encontrar espacio libre incluso después de compactar");
                enviar_error_memoria(fd_conexion);
            }

            break;
        }
        case OP_ELIMINAR_SEGMENTO:
        {
            uint32_t pid;
            uint32_t sid;

            int offset = 0;

            memcpy(&pid, paquete->buffer->stream + offset, sizeof(uint32_t));
            offset += sizeof(uint32_t);

            memcpy(&sid, paquete->buffer->stream + offset, sizeof(uint32_t));
            offset += sizeof(uint32_t);

            eliminar_segmento_por_ids(tabla_de_segmentos, pid, sid);
            enviar_ok_memoria(fd_conexion);
            break;
        }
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
