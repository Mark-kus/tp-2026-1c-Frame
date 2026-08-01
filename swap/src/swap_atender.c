#include "swap_atender.h"

void swap_informar_tamanios(int socket_kernel, t_swap_file *swap)
{
    uint32_t tam_stream = sizeof(uint32_t) * 2;
    void *stream = malloc(tam_stream);
    int offset = 0;

    memcpy((char *)stream + offset, &swap->size_total, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy((char *)stream + offset, &swap->block_size, sizeof(uint32_t));

    enviar_y_eliminar_paquete(socket_kernel, OP_SWAP_INFO, stream, tam_stream);

    log_info(logger, "Informado a Kernel Memory -> Tamaño total: %u | Tamaño de bloque: %u",
             swap->size_total, swap->block_size);
}

static void atender_leer(int socket_kernel, t_swap_file *swap, t_paquete *pedido)
{
    uint32_t nro_bloque;
    memcpy(&nro_bloque, pedido->buffer->stream, sizeof(uint32_t));

    void *contenido = malloc(swap->block_size);

    if (swap_file_leer_bloque(swap, nro_bloque, contenido) == -1)
    {
        free(contenido);
        int32_t status = -1;
        void *stream_error = malloc(sizeof(int32_t));
        memcpy(stream_error, &status, sizeof(int32_t));
        enviar_y_eliminar_paquete(socket_kernel, OP_SWAP_RESPUESTA_LECTURA, stream_error, sizeof(int32_t));
        return;
    }

    log_info(logger, "## Lectura del bloque: %u", nro_bloque);

    enviar_y_eliminar_paquete(socket_kernel, OP_SWAP_RESPUESTA_LECTURA, contenido, swap->block_size);
}

static void atender_escribir(int socket_kernel, t_swap_file *swap, t_paquete *pedido)
{
    uint32_t nro_bloque;
    memcpy(&nro_bloque, pedido->buffer->stream, sizeof(uint32_t));

    void *contenido = (char *)pedido->buffer->stream + sizeof(uint32_t);

    int32_t status = swap_file_escribir_bloque(swap, nro_bloque, contenido);

    if (status != -1)
        log_info(logger, "## Escritura del bloque: %u", nro_bloque);

    void *stream_resp = malloc(sizeof(int32_t));
    memcpy(stream_resp, &status, sizeof(int32_t));
    enviar_y_eliminar_paquete(socket_kernel, OP_SWAP_RESPUESTA_ESCRITURA, stream_resp, sizeof(int32_t));
}

void swap_atender_kernel(int socket_kernel, t_swap_file *swap)
{
    while (1)
    {
        t_paquete *pedido = recibir_paquete_socket(socket_kernel);

        if (pedido == NULL)
        {
            log_warning(logger, "Kernel Memory se desconecto. Finaliza SWAP.");
            break;
        }

        switch (pedido->codigo_operacion)
        {
        case OP_SWAP_LEER_BLOQUE:
            atender_leer(socket_kernel, swap, pedido);
            break;
        case OP_SWAP_ESCRIBIR_BLOQUE:
            atender_escribir(socket_kernel, swap, pedido);
            break;
        default:
            log_warning(logger, "Operacion desconocida recibida: %d", pedido->codigo_operacion);
            break;
        }

        eliminar_paquete(pedido);
    }
}
