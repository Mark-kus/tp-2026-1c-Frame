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