#include "fetch.h"
#include "main.h"
#include <mensajes.h>
#include <structs.h>
#include <string.h>
#include <stdlib.h>

char *fetch(int fd_memoria, uint32_t pid, uint32_t pc) {
    log_info(logger, "## PID: %u - FETCH - Program Counter: %u", pid, pc);

    // Construir request: [uint32_t PID][uint32_t PC]
    t_paquete *paquete = malloc(sizeof(t_paquete));
    paquete->codigo_operacion = OP_FETCH_INSTRUCCION;
    paquete->buffer = malloc(sizeof(t_buffer));
    paquete->buffer->size = sizeof(uint32_t) * 2;
    paquete->buffer->stream = malloc(paquete->buffer->size);

    memcpy(paquete->buffer->stream, &pid, sizeof(uint32_t));
    memcpy((char *)paquete->buffer->stream + sizeof(uint32_t), &pc, sizeof(uint32_t));

    int resultado = enviar_paquete(fd_memoria, paquete);
    eliminar_paquete(paquete);

    if (resultado == -1) {
        log_error(logger, "## PID: %u - Error al enviar pedido de FETCH al Kernel Memory", pid);
        return NULL;
    }

    // Recibir respuesta: [uint32_t len][char[len] instruccion]
    t_paquete *respuesta = recibir_paquete_socket(fd_memoria);
    if (respuesta == NULL) {
        log_error(logger, "## PID: %u - Error al recibir respuesta de FETCH del Kernel Memory", pid);
        return NULL;
    }

    if (respuesta->codigo_operacion != OP_RESPUESTA_INSTRUCCION) {
        log_error(logger, "## PID: %u - Opcode inesperado en respuesta de FETCH: %d", pid, respuesta->codigo_operacion);
        eliminar_paquete(respuesta);
        return NULL;
    }

    uint32_t len;
    memcpy(&len, respuesta->buffer->stream, sizeof(uint32_t));

    char *instruccion = malloc(len + 1);
    memcpy(instruccion, (char *)respuesta->buffer->stream + sizeof(uint32_t), len);
    instruccion[len] = '\0';

    eliminar_paquete(respuesta);
    return instruccion;
}
