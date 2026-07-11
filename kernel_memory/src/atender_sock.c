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

            t_registros *stream_resp = malloc(sizeof(t_registros));
            if (stream_resp == NULL)
            {
                log_error(logger, "Error al alocar respuesta de contexto para PID %u", pid);
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }
            *stream_resp = registros;

            if (enviar_y_eliminar_paquete(fd_conexion, OP_OK, stream_resp, sizeof(t_registros)) <= 0)
            {
                log_error(logger, "Error enviando contexto al CPU para PID %u", pid);
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            log_info(logger, "PID: %u - Contexto enviado al CPU (PC=%u)", pid, registros.PC);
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
        case OP_MEMORY_READ:
        case OP_MEMORY_WRITE:
        case OP_MEMORY_CREATE_SEGMENT:
            // Solo se responde con OK por ahora, la lógica para cada uno se implementará después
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
