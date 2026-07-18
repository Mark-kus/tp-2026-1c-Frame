#include "atender_cpu.h"

static int enviar_instruccion_memoria(int fd_conexion, uint32_t pid, uint32_t pc, char *instruccion)
{
    char *instruccion_a_enviar = NULL;

    char *instruccion_origen = (instruccion != NULL) ? instruccion : "";

    instruccion_a_enviar = string_duplicate(instruccion_origen);
    if (instruccion_a_enviar == NULL)
    {
        return -1;
    }

    uint32_t size = (uint32_t)(strlen(instruccion_a_enviar) + 1);

    log_info(logger,
             "PID: %u - Obtener instrucción: %u - Instrucción: %s",
             pid,
             pc,
             instruccion_a_enviar);

    return enviar_y_eliminar_paquete(fd_conexion,
                                     OP_OK,
                                     instruccion_a_enviar,
                                     size);
}

static int procesar_fetch_instruccion(int fd_conexion, t_paquete *paquete)
{
    if (paquete->buffer == NULL ||
        paquete->buffer->stream == NULL ||
        paquete->buffer->size < sizeof(uint32_t) * 2)
    {
        log_error(logger, "Paquete de fetch inválido");
        return -1;
    }

    uint32_t pid;
    uint32_t pc;

    memcpy(&pid, paquete->buffer->stream, sizeof(uint32_t));
    memcpy(&pc,
           (char *)paquete->buffer->stream + sizeof(uint32_t),
           sizeof(uint32_t));

    char *instruccion = gestor_instrucciones_obtener(pid, pc);

    if (instruccion == NULL)
    {
        log_error(logger,
                  "No se encontró la instrucción para PID %u y PC %u",
                  pid,
                  pc);
    }

    return enviar_instruccion_memoria(fd_conexion,
                                      pid,
                                      pc,
                                      instruccion);
}

void *atender_cpu(void *fd_conexion_ptr)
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
        case OP_PSEUDOCODE_READ:

            if (procesar_fetch_instruccion(fd_conexion, paquete) <= 0)
            {
                log_error(logger, "No se pudo responder al fetch");
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            break;

        case OP_SOLICITAR_CONTEXTO:
        {
            if (paquete->buffer == NULL || paquete->buffer->stream == NULL ||
                paquete->buffer->size < sizeof(uint32_t))
            {
                log_error(logger, "Paquete OP_SOLICITAR_CONTEXTO inválido");
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            uint32_t pid = 0;
            memcpy(&pid, paquete->buffer->stream, sizeof(uint32_t));

            t_registros registros = gestor_contexto_obtener(pid);
            t_tabla_segmentos segmentos_del_pid = {0};
            segmentos_del_pid.entradas = list_create();
            obtener_segmentos_por_pid(tabla_de_segmentos, pid, segmentos_del_pid.entradas);
            segmentos_del_pid.cantidad = list_size(segmentos_del_pid.entradas);

            // Payload: [t_registros][uint32_t cantidad_segmentos][t_segmento × cantidad]
            uint32_t bytes_segmentos = segmentos_del_pid.cantidad * sizeof(t_segmento);
            uint32_t tam_paquete = sizeof(t_registros) + sizeof(uint32_t) + bytes_segmentos;

            void *stream_resp = malloc(tam_paquete);
            if (stream_resp == NULL)
            {
                log_error(logger, "Error al alocar respuesta de contexto para PID %u", pid);
                list_destroy(segmentos_del_pid.entradas);
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            char *cursor = stream_resp;
            memcpy(cursor, &registros, sizeof(t_registros));
            cursor += sizeof(t_registros);
            memcpy(cursor, &segmentos_del_pid.cantidad, sizeof(uint32_t));
            cursor += sizeof(uint32_t);

            // Los segmentos van uno por uno: `entradas` es una t_list (nodos enlazados),
            // no un array plano, asi que copiarla de una sola vez mandaria punteros.
            for (uint32_t i = 0; i < segmentos_del_pid.cantidad; i++)
            {
                t_segmento *segmento = list_get(segmentos_del_pid.entradas, i);
                memcpy(cursor, segmento, sizeof(t_segmento));
                cursor += sizeof(t_segmento);
            }

            // La lista es solo el contenedor del recorrido; los t_segmento siguen
            // siendo de tabla_de_segmentos, asi que se destruye sin liberar elementos.
            list_destroy(segmentos_del_pid.entradas);

            if (enviar_y_eliminar_paquete(fd_conexion, OP_OK, stream_resp, tam_paquete) <= 0)
            {
                log_error(logger, "Error enviando contexto al CPU para PID %u", pid);
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            log_info(logger, "PID: %u - Contexto enviado al CPU (PC=%u, segmentos=%u)",
                     pid, registros.PC, segmentos_del_pid.cantidad);
            break;
        }
        case OP_GUARDAR_CONTEXTO:
        {
            if (paquete->buffer == NULL || paquete->buffer->stream == NULL ||
                paquete->buffer->size < sizeof(uint32_t) + sizeof(t_registros))
            {
                log_error(logger, "Paquete OP_GUARDAR_CONTEXTO inválido");
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            uint32_t pid = 0;
            memcpy(&pid, paquete->buffer->stream, sizeof(uint32_t));

            t_registros registros;
            memcpy(&registros, (char *)paquete->buffer->stream + sizeof(uint32_t), sizeof(t_registros));

            gestor_contexto_guardar(pid, registros);

            int *ok = malloc(sizeof(int));
            if (ok == NULL)
            {
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }
            *ok = 0;

            if (enviar_y_eliminar_paquete(fd_conexion, OP_OK, ok, sizeof(int)) <= 0)
            {
                log_error(logger, "Error enviando OK de contexto guardado para PID %u", pid);
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }
            break;
        }
        case OP_MEMORY_LAYOUT_REQUEST:
        {
            // Respuesta: [uint32_t TAM_MAX][uint32_t cantidad_sticks][uint32_t sizes[]]
            uint32_t cantidad_sticks = 0;
            uint32_t *sizes = NULL;

            obtener_sticks_y_tamanios(tabla_de_sticks, &cantidad_sticks, &sizes);
            if (sizes == 0 && cantidad_sticks > 0)
            {
                log_error(logger, "Error al obtener tamanios de sticks");
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            uint32_t bytes_sticks = cantidad_sticks * sizeof(uint32_t);
            uint32_t tam_paquete = sizeof(uint32_t) * 2 + bytes_sticks;

            void *stream = malloc(tam_paquete);
            if (stream == NULL)
            {
                log_error(logger, "Error al alocar respuesta de layout");
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            char *cursor = stream;
            memcpy(cursor, &TAM_MAX_SEGMENTO, sizeof(uint32_t));
            cursor += sizeof(uint32_t);
            memcpy(cursor, &cantidad_sticks, sizeof(uint32_t));
            cursor += sizeof(uint32_t);
            if (bytes_sticks > 0)
                memcpy(cursor, sizes, bytes_sticks);
            free(sizes);

            if (enviar_y_eliminar_paquete(fd_conexion, OP_OK, stream, tam_paquete) <= 0)
            {
                log_error(logger, "Error enviando layout al CPU");
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            log_info(logger, "Layout enviado al CPU (TAM_MAX=%u, sticks=%u)", TAM_MAX_SEGMENTO, cantidad_sticks);
            break;
        }
        case OP_MEMORY_READ:
        case OP_MEMORY_WRITE:
            // Stubs: se implementan cuando llegue MEM_ALLOC/MEM_FREE
            if (enviar_ok_memoria(fd_conexion) <= 0)
            {
                log_error(logger, "No se pudo responder OK al pedido de memoria");
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }
            break;

        default:

            log_error(logger,
                      "CPU envió opcode inválido: %d",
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