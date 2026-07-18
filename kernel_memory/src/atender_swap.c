#include "atender_swap.h"
#include "gestor_swap.h"
#include <structs.h>
#include <mensajes.h>
#include <commons/log.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

extern t_log *logger;

void *atender_swap(void *fd_conexion_ptr)
{
    int fd_conexion = *((int *)fd_conexion_ptr);
    free(fd_conexion_ptr);

    t_paquete *paquete = recibir_paquete_socket(fd_conexion);

    if (paquete == NULL)
    {
        log_error(logger, "Swap se desconectó antes de informar sus tamaños");
        close(fd_conexion);
        return NULL;
    }

    if (paquete->codigo_operacion != OP_SWAP_INFO || paquete->buffer->size < sizeof(uint32_t) * 2)
    {
        log_error(logger, "Se esperaba OP_SWAP_INFO y se recibió otra operación (%d)", paquete->codigo_operacion);
        eliminar_paquete(paquete);
        close(fd_conexion);
        return NULL;
    }

    uint32_t size_total, block_size;
    memcpy(&size_total, paquete->buffer->stream, sizeof(uint32_t));
    memcpy(&block_size, (char *)paquete->buffer->stream + sizeof(uint32_t), sizeof(uint32_t));

    eliminar_paquete(paquete);

    gestor_swap_registrar(fd_conexion, size_total, block_size);

    log_info(logger, "SWAP informó -> Tamaño total: %u | Tamaño de bloque: %u", size_total, block_size);
    log_info(logger, "Conexión con Swap lista (fd=%d) para atender pedidos de bloques", fd_conexion);

    
    return NULL;
}

