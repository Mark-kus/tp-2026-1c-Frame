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
        // Formato: [uint32_t pid][uint32_t dir_logica][uint32_t tamanio].
        // dir_logica = [id_segmento | desplazamiento], igual que la MMU de
        // la CPU (num_segmento = dir_logica / TAM_MAX_SEGMENTO), pero acá la
        // traduce Kernel Memory (el Scheduler manda la lógica tal cual,
        // según permite el enunciado).
        case OP_MEMORY_READ:
        {
            if (paquete->buffer == NULL || paquete->buffer->stream == NULL ||
                paquete->buffer->size < sizeof(uint32_t) * 3)
            {
                log_error(logger, "Paquete OP_MEMORY_READ inválido");
                enviar_error_memoria(fd_conexion);
                break;
            }

            uint32_t pid, dir_logica, tamanio;
            int offset = 0;
            memcpy(&pid, (char *)paquete->buffer->stream + offset, sizeof(uint32_t));
            offset += sizeof(uint32_t);
            memcpy(&dir_logica, (char *)paquete->buffer->stream + offset, sizeof(uint32_t));
            offset += sizeof(uint32_t);
            memcpy(&tamanio, (char *)paquete->buffer->stream + offset, sizeof(uint32_t));

            int id_segmento = (int)(dir_logica / TAM_MAX_SEGMENTO);
            int desplazamiento = (int)(dir_logica % TAM_MAX_SEGMENTO);

            t_segmento *segmento = buscar_segmento_por_ids(tabla_de_segmentos, (int)pid, id_segmento);
            if (segmento == NULL || desplazamiento + (int)tamanio > segmento->tamanio)
            {
                log_error(logger, "PID: %u - Lectura fuera de segmento (dir_logica=%u, tamanio=%u)",
                          pid, dir_logica, tamanio);
                enviar_error_memoria(fd_conexion);
                break;
            }

            int direccion_fisica = segmento->base + desplazamiento;
            void *datos_leidos = leer_memoria_stick(tabla_de_sticks, direccion_fisica, (int)tamanio);
            if (datos_leidos == NULL)
            {
                enviar_error_memoria(fd_conexion);
                break;
            }

            log_info(logger, "## PID: %u - Lectura - Dir. Física: %d - Tamaño: %u", pid, direccion_fisica, tamanio);

            if (enviar_y_eliminar_paquete(fd_conexion, OP_OK, datos_leidos, tamanio) <= 0)
            {
                log_error(logger, "Error enviando datos leídos al Scheduler para PID %u", pid);
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            break;
        }
        case OP_MEMORY_WRITE:
        {
            if (paquete->buffer == NULL || paquete->buffer->stream == NULL ||
                paquete->buffer->size < sizeof(uint32_t) * 3)
            {
                log_error(logger, "Paquete OP_MEMORY_WRITE inválido");
                enviar_error_memoria(fd_conexion);
                break;
            }

            uint32_t pid, dir_logica, tamanio;
            int offset = 0;
            memcpy(&pid, (char *)paquete->buffer->stream + offset, sizeof(uint32_t));
            offset += sizeof(uint32_t);
            memcpy(&dir_logica, (char *)paquete->buffer->stream + offset, sizeof(uint32_t));
            offset += sizeof(uint32_t);
            memcpy(&tamanio, (char *)paquete->buffer->stream + offset, sizeof(uint32_t));
            offset += sizeof(uint32_t);

            if (paquete->buffer->size < sizeof(uint32_t) * 3 + tamanio)
            {
                log_error(logger, "Paquete OP_MEMORY_WRITE truncado");
                enviar_error_memoria(fd_conexion);
                break;
            }

            void *datos = (char *)paquete->buffer->stream + offset;

            int id_segmento = (int)(dir_logica / TAM_MAX_SEGMENTO);
            int desplazamiento = (int)(dir_logica % TAM_MAX_SEGMENTO);

            t_segmento *segmento = buscar_segmento_por_ids(tabla_de_segmentos, (int)pid, id_segmento);
            if (segmento == NULL || desplazamiento + (int)tamanio > segmento->tamanio)
            {
                log_error(logger, "PID: %u - Escritura fuera de segmento (dir_logica=%u, tamanio=%u)",
                          pid, dir_logica, tamanio);
                enviar_error_memoria(fd_conexion);
                break;
            }

            int direccion_fisica = segmento->base + desplazamiento;
            if (escribir_memoria_stick(tabla_de_sticks, direccion_fisica, (int)tamanio, datos) != 0)
            {
                enviar_error_memoria(fd_conexion);
                break;
            }

            log_info(logger, "## PID: %u - Escritura - Dir. Física: %d - Tamaño: %u", pid, direccion_fisica, tamanio);
            enviar_ok_memoria(fd_conexion);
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
