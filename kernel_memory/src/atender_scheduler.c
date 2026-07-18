#include "atender_scheduler.h"

// Hilo de la conexion de eventos. No lee pedidos: sólo mantiene el socket abierto
// (fd_scheduler lo usan atender_stick y compania para notificar) y detecta la caida.
void *atender_scheduler_eventos(void *fd_conexion_ptr)
{
    int fd_conexion = *((int *)fd_conexion_ptr);
    free(fd_conexion_ptr);

    // Se queda bloqueado hasta que el Scheduler cierre: por este canal el Scheduler
    // no manda nada, solo recibe.
    t_paquete *paquete;
    while ((paquete = recibir_paquete_socket(fd_conexion)) != NULL)
    {
        log_warning(logger, "El Scheduler mandó un paquete por el canal de eventos (opcode %d); se ignora",
                    paquete->codigo_operacion);
        eliminar_paquete(paquete);
    }

    log_warning(logger, "Se cerró el canal de eventos con el Scheduler");

    wait_fd_scheduler();
    if (fd_scheduler == fd_conexion)
        fd_scheduler = -1;
    signal_fd_scheduler();

    close(fd_conexion);
    return NULL;
}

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

        case OP_CREAR_PROCESO:
        {
            // [PID][prioridad][largo_path][path]
            if (paquete->buffer->size < sizeof(uint32_t) * 3)
            {
                log_error(logger, "Paquete OP_CREAR_PROCESO truncado");
                enviar_error_memoria(fd_conexion);
                break;
            }

            uint32_t pid;
            uint32_t prioridad;
            uint32_t largo_path;
            int offset = 0;

            memcpy(&pid, paquete->buffer->stream + offset, sizeof(uint32_t));
            offset += sizeof(uint32_t);

            memcpy(&prioridad, paquete->buffer->stream + offset, sizeof(uint32_t));
            offset += sizeof(uint32_t);

            memcpy(&largo_path, paquete->buffer->stream + offset, sizeof(uint32_t));
            offset += sizeof(uint32_t);

            if (paquete->buffer->size < (uint32_t)offset + largo_path)
            {
                log_error(logger, "Path de OP_CREAR_PROCESO truncado para PID %u", pid);
                enviar_error_memoria(fd_conexion);
                break;
            }

            // El path viaja sin '\0' (se manda strlen bytes), asi que se copia a
            // un buffer propio y se cierra a mano.
            char *path = malloc(largo_path + 1);
            if (path == NULL)
            {
                enviar_error_memoria(fd_conexion);
                break;
            }
            memcpy(path, paquete->buffer->stream + offset, largo_path);
            path[largo_path] = '\0';

            if (gestor_instrucciones_cargar(pid, path) != 0)
            {
                log_error(logger, "No se pudo cargar el pseudocódigo '%s' del PID %u", path, pid);
                free(path);
                enviar_error_memoria(fd_conexion);
                break;
            }

            // Deja el contexto inicial en cero para que el primer fetch arranque en PC=0.
            t_registros registros_iniciales = {0};
            gestor_contexto_guardar(pid, registros_iniciales);

            log_info(logger, "## PID: %u - Proceso creado - Prioridad: %u - Pseudocódigo: %s",
                     pid, prioridad, path);
            free(path);

            enviar_ok_memoria(fd_conexion);
            break;
        }

        case OP_SUSPENDER_PROCESO:
        {
            if (paquete->buffer->size < sizeof(uint32_t))
            {
                enviar_error_memoria(fd_conexion);
                break;
            }

            uint32_t pid;
            memcpy(&pid, paquete->buffer->stream, sizeof(uint32_t));

            uint32_t bytes_liberados = 0;
            if (suspender_proceso(pid, &bytes_liberados) != 0)
            {
                enviar_error_memoria(fd_conexion);
                break;
            }

            uint32_t *respuesta = malloc(sizeof(uint32_t));
            *respuesta = bytes_liberados;
            enviar_y_eliminar_paquete(fd_conexion, OP_OK, respuesta, sizeof(uint32_t));
            break;
        }

        case OP_DESUSPENDER_PROCESO:
        {
            if (paquete->buffer->size < sizeof(uint32_t))
            {
                enviar_error_memoria(fd_conexion);
                break;
            }

            uint32_t pid;
            memcpy(&pid, paquete->buffer->stream, sizeof(uint32_t));

            if (desuspender_proceso(pid) != 0)
            {
                // No es un error del pedido: simplemente no hay lugar todavía.
                enviar_error_memoria(fd_conexion);
                break;
            }

            enviar_ok_memoria(fd_conexion);
            break;
        }

        case OP_CONSULTAR_ESPACIO:
        {
            if (paquete->buffer->size < sizeof(uint32_t))
            {
                enviar_error_memoria(fd_conexion);
                break;
            }

            uint32_t pid;
            memcpy(&pid, paquete->buffer->stream, sizeof(uint32_t));

            uint32_t bytes_requeridos = 0;
            uint32_t entra = proceso_entra_sin_compactar(pid, &bytes_requeridos) ? 1 : 0;

            // [entra_sin_compactar][bytes_requeridos]
            uint32_t size = sizeof(uint32_t) * 2;
            void *respuesta = malloc(size);
            memcpy(respuesta, &entra, sizeof(uint32_t));
            memcpy((char *)respuesta + sizeof(uint32_t), &bytes_requeridos, sizeof(uint32_t));

            enviar_y_eliminar_paquete(fd_conexion, OP_OK, respuesta, size);
            break;
        }

        case OP_FINALIZAR_PROCESO:
        {
            if (paquete->buffer->size < sizeof(uint32_t))
            {
                log_error(logger, "Paquete OP_FINALIZAR_PROCESO truncado");
                enviar_error_memoria(fd_conexion);
                break;
            }

            uint32_t pid;
            memcpy(&pid, paquete->buffer->stream, sizeof(uint32_t));

            // Los segmentos se sacan de a uno: eliminar_segmento_por_ids necesita el
            // sid, asi que primero se listan los del proceso.
            t_list *segmentos_del_pid = list_create();
            obtener_segmentos_por_pid(tabla_de_segmentos, pid, segmentos_del_pid);

            uint32_t liberados = 0;
            for (int i = 0; i < list_size(segmentos_del_pid); i++)
            {
                t_segmento *segmento = list_get(segmentos_del_pid, i);
                liberados += segmento->tamanio;
                eliminar_segmento_por_ids(tabla_de_segmentos, pid, segmento->id_segmento);
            }
            list_destroy(segmentos_del_pid);

            gestor_instrucciones_liberar(pid);
            gestor_contexto_liberar(pid);

            log_info(logger, "## PID: %u - Proceso finalizado - Bytes liberados: %u", pid, liberados);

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
            uint32_t memoria_total = 0;
            calcular_memoria_total(tabla_de_sticks, &memoria_total);

            // Validar maximo espacio de segmento
            if (tamanio_solicitado > TAM_MAX_SEGMENTO)
            {
                log_error(logger, "Tamaño de segmento excede el máximo permitido");
                enviar_error_memoria(fd_conexion);
                break;
            }
            // Validar que haya espacio suficiente en la memoria total
            if (tamanio_solicitado > memoria_total)
            {
                log_error(logger, "No hay suficiente espacio en la memoria total");
                enviar_error_memoria(fd_conexion);
                break;
            }

            int base_encontrada = buscar_base_libre(tabla_de_segmentos, tamanio_solicitado, memoria_total, ALLOCATION_STRATEGY);

            // Si encontró lugar (!= -1) crea el segmento
            if (base_encontrada != -1)
            {
                agregar_segmento(tabla_de_segmentos, pid, sid, base_encontrada, tamanio_solicitado);
                enviar_ok_memoria(fd_conexion);
                break;
            }

            // Si no se encontró, hay que compactar. El Scheduler tiene que desalojar
            // todas las CPUs y recien ahi responder OP_OK; hasta entonces nos quedamos
            // esperando su respuesta.
            log_error(logger, "No se encontró espacio libre, es necesario compactar la memoria");
            uint32_t *aviso_compactacion = calloc(1, sizeof(uint32_t));
            enviar_y_eliminar_paquete(fd_conexion, OP_INFORMAR_COMPACTACION, aviso_compactacion, sizeof(uint32_t));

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
            base_encontrada = buscar_base_libre(tabla_de_segmentos, tamanio_solicitado, memoria_total, ALLOCATION_STRATEGY);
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
