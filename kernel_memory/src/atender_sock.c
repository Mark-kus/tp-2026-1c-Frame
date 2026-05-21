#include "atender_sock.h"
#include <stdlib.h>
#include <string.h>
#include <commons/string.h>
#include <conexiones.h>
#include <mensajes.h>
#include "gestor_instrucciones.h"

static int enviar_ok_memoria(int fd_conexion)
{
    t_paquete paquete_respuesta;
    t_buffer buffer_respuesta;
    int resultado = 0;

    paquete_respuesta.codigo_operacion = OP_OK;
    paquete_respuesta.buffer = &buffer_respuesta;
    paquete_respuesta.buffer->size = sizeof(int);
    paquete_respuesta.buffer->stream = &resultado;

    return enviar_paquete(fd_conexion, &paquete_respuesta);
}

static int enviar_instruccion_memoria(int fd_conexion, const char *instruccion)
{
    t_paquete paquete_respuesta;
    t_buffer buffer_respuesta;
    char *instruccion_a_enviar = NULL;

    if (instruccion != NULL)
    {
        instruccion_a_enviar = string_duplicate(instruccion);
        if (instruccion_a_enviar == NULL)
        {
            return -1;
        }
    }
    else
    {
        instruccion_a_enviar = string_duplicate("");
        if (instruccion_a_enviar == NULL)
        {
            return -1;
        }
    }

    paquete_respuesta.codigo_operacion = OP_OK;
    paquete_respuesta.buffer = &buffer_respuesta;
    paquete_respuesta.buffer->size = strlen(instruccion_a_enviar) + 1;
    paquete_respuesta.buffer->stream = instruccion_a_enviar;

    int resultado_envio = enviar_paquete(fd_conexion, &paquete_respuesta);

    log_info(logger, "PID: %u - Obtener instrucción: %u - Instrucción: %s",
             *((uint32_t *)paquete_respuesta.buffer->stream),
             *((uint32_t *)((char *)paquete_respuesta.buffer->stream + sizeof(uint32_t))),
             instruccion_a_enviar);

    free(instruccion_a_enviar);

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

    return enviar_instruccion_memoria(fd_conexion, instruccion);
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
