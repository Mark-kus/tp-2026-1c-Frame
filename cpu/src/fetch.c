#include "fetch.h"
#include "main.h"
#include <mensajes.h>
#include <structs.h>
#include <string.h>
#include <stdlib.h>

char *fetch(int fd_memoria, uint32_t pid, uint32_t pc) {
    log_info(logger, "## PID: %u - FETCH - Program Counter: %u", pid, pc);

    // Construir request: [uint32_t PID][uint32_t PC]
    uint32_t size = sizeof(uint32_t) * 2;
    void *stream = malloc(size);
    if (stream == NULL) {
        log_error(logger, "## PID: %u - Error allocando stream para FETCH", pid);
        return NULL;
    }
    memcpy(stream, &pid, sizeof(uint32_t));
    memcpy((char *)stream + sizeof(uint32_t), &pc, sizeof(uint32_t));

    int resultado = enviar_y_eliminar_paquete(fd_memoria, OP_PSEUDOCODE_READ, stream, size);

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

    if (respuesta->codigo_operacion != OP_OK) {
        log_error(logger, "## PID: %u - Opcode inesperado en respuesta de FETCH: %d", pid, respuesta->codigo_operacion);
        eliminar_paquete(respuesta);
        return NULL;
    }

    // KM envía el string con null terminator incluido en el size
    char *instruccion = malloc(respuesta->buffer->size);
    memcpy(instruccion, respuesta->buffer->stream, respuesta->buffer->size);

    eliminar_paquete(respuesta);
    return instruccion;
}
