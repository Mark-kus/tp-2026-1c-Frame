#include "atender_sock.h"

static int enviar_ok_memoria(int fd_conexion)
{
    int *resultado = malloc(sizeof(int));

    if (resultado == NULL)
    {
        return -1;
    }

    *resultado = 0;

    return enviar_y_eliminar_paquete(fd_conexion, OP_OK, resultado, sizeof(int));
}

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

    log_info(logger, "PID: %u - Obtener instrucción: %u - Instrucción: %s",
             pid,
             pc,
             instruccion_a_enviar);

    int resultado_envio = enviar_y_eliminar_paquete(fd_conexion, OP_OK, instruccion_a_enviar, size);

    return resultado_envio;
}

static int procesar_fetch_instruccion(int fd_conexion, t_paquete *paquete)
{
    if (paquete->buffer == NULL || paquete->buffer->stream == NULL || paquete->buffer->size < sizeof(uint32_t) * 2)
    {
        log_error(logger, "Paquete de fetch inválido");
        return -1;
    }

    uint32_t pid = 0;
    uint32_t pc = 0;
    memcpy(&pid, paquete->buffer->stream, sizeof(uint32_t));
    memcpy(&pc, (char *)paquete->buffer->stream + sizeof(uint32_t), sizeof(uint32_t));

    char *instruccion = gestor_instrucciones_obtener(pid, pc);
    if (instruccion == NULL)
    {
        log_error(logger, "No se encontró la instrucción para PID %u y PC %u", pid, pc);
    }

    return enviar_instruccion_memoria(fd_conexion, pid, pc, instruccion);
}

void *atender_sock(void *fd_conexion_ptr)
{
    int fd_conexion = *((int *)fd_conexion_ptr);
    free(fd_conexion_ptr);

    if (procesar_handshake_servidor(fd_conexion) == -1)
    {
        close(fd_conexion);
        return NULL;
    }

    while (1)
    {
        t_paquete *paquete = recibir_paquete_socket(fd_conexion);
        if (paquete == NULL)
        {
            break;
        }

        switch (paquete->codigo_operacion)
        {
        case OP_PSEUDOCODE_READ:
            if (procesar_fetch_instruccion(fd_conexion, paquete) <= 0)
            {
                log_error(logger, "No se pudo responder al fetch de instrucción");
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
            t_tabla_segmentos tabla = gestor_segmentos_obtener(pid);

            // Payload: [t_registros][uint32_t cantidad_segmentos][t_entrada_segmento × cantidad]
            uint32_t bytes_segmentos = tabla.cantidad * sizeof(t_entrada_segmento);
            uint32_t size = sizeof(t_registros) + sizeof(uint32_t) + bytes_segmentos;

            void *stream_resp = malloc(size);
            if (stream_resp == NULL)
            {
                log_error(logger, "Error al alocar respuesta de contexto para PID %u", pid);
                if (tabla.entradas)
                    free(tabla.entradas);
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            char *cursor = stream_resp;
            memcpy(cursor, &registros, sizeof(t_registros));
            cursor += sizeof(t_registros);
            memcpy(cursor, &tabla.cantidad, sizeof(uint32_t));
            cursor += sizeof(uint32_t);
            if (bytes_segmentos > 0)
                memcpy(cursor, tabla.entradas, bytes_segmentos);

            if (tabla.entradas)
                free(tabla.entradas);

            if (enviar_y_eliminar_paquete(fd_conexion, OP_OK, stream_resp, size) <= 0)
            {
                log_error(logger, "Error enviando contexto al CPU para PID %u", pid);
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            log_info(logger, "PID: %u - Contexto enviado al CPU (PC=%u, segmentos=%u)",
                     pid, registros.PC, tabla.cantidad);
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
        case OP_MEMORY_CREATE_SEGMENT:
            // Al arrancar, cada memory_stick nos manda su tamaño (CLI arg → notificar_tamano_a_kernel_memory).
            // Lo guardamos para exponerlo al CPU vía OP_MEMORY_LAYOUT_REQUEST.
            if (paquete->buffer != NULL && paquete->buffer->stream != NULL &&
                paquete->buffer->size >= sizeof(uint32_t))
            {
                uint32_t size_stick = 0;
                memcpy(&size_stick, paquete->buffer->stream, sizeof(uint32_t));
                gestor_segmentos_registrar_stick(size_stick);
            }
            if (enviar_ok_memoria(fd_conexion) <= 0)
            {
                log_error(logger, "No se pudo responder OK al registro de stick");
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }
            break;
        case OP_MEMORY_LAYOUT_REQUEST:
        {
            // Respuesta: [uint32_t TAM_MAX][uint32_t cantidad_sticks][uint32_t sizes[]]
            uint32_t tam_max = gestor_segmentos_get_tam_max();
            uint32_t cantidad_sticks = 0;
            uint32_t *sizes = gestor_segmentos_get_sticks(&cantidad_sticks);

            uint32_t bytes_sticks = cantidad_sticks * sizeof(uint32_t);
            uint32_t size_total = sizeof(uint32_t) * 2 + bytes_sticks;

            void *stream = malloc(size_total);
            if (stream == NULL)
            {
                log_error(logger, "Error al alocar respuesta de layout");
                if (sizes)
                    free(sizes);
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            char *cursor = stream;
            memcpy(cursor, &tam_max, sizeof(uint32_t));
            cursor += sizeof(uint32_t);
            memcpy(cursor, &cantidad_sticks, sizeof(uint32_t));
            cursor += sizeof(uint32_t);
            if (bytes_sticks > 0)
                memcpy(cursor, sizes, bytes_sticks);

            if (sizes)
                free(sizes);

            if (enviar_y_eliminar_paquete(fd_conexion, OP_OK, stream, size_total) <= 0)
            {
                log_error(logger, "Error enviando layout al CPU");
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            log_info(logger, "Layout enviado al CPU (TAM_MAX=%u, sticks=%u)", tam_max, cantidad_sticks);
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
            log_error(logger, "Opcode de memoria no soportado: %d", paquete->codigo_operacion);
            eliminar_paquete(paquete);
            close(fd_conexion);
            return NULL;
        }

        eliminar_paquete(paquete);
    }

    close(fd_conexion);

    return NULL;
}
