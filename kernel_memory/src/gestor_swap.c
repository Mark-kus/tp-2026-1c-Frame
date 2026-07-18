#include "gestor_swap.h"
#include <structs.h>
#include <mensajes.h>
#include <commons/log.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

extern t_log *logger;

int fd_swap = -1;
uint32_t swap_size_total = 0;
uint32_t swap_block_size = 0;

static pthread_mutex_t mutex_swap;

void gestor_swap_init(void)
{
    pthread_mutex_init(&mutex_swap, NULL);
}

void gestor_swap_registrar(int fd, uint32_t size_total, uint32_t block_size)
{
    pthread_mutex_lock(&mutex_swap);
    fd_swap = fd;
    swap_size_total = size_total;
    swap_block_size = block_size;
    pthread_mutex_unlock(&mutex_swap);
}

int swap_leer_bloque(uint32_t nro_bloque, void *buffer_destino)
{
    pthread_mutex_lock(&mutex_swap);

    if (fd_swap == -1)
    {
        log_error(logger, "No hay conexión con Swap");
        pthread_mutex_unlock(&mutex_swap);
        return -1;
    }

    void *stream = malloc(sizeof(uint32_t));
    memcpy(stream, &nro_bloque, sizeof(uint32_t));

    if (enviar_y_eliminar_paquete(fd_swap, OP_SWAP_LEER_BLOQUE, stream, sizeof(uint32_t)) <= 0)
    {
        log_error(logger, "Error al pedir lectura de bloque #%u a Swap", nro_bloque);
        pthread_mutex_unlock(&mutex_swap);
        return -1;
    }

    t_paquete *respuesta = recibir_paquete_socket(fd_swap);
    if (respuesta == NULL)
    {
        log_error(logger, "Swap se desconectó al pedir lectura de bloque #%u", nro_bloque);
        pthread_mutex_unlock(&mutex_swap);
        return -1;
    }

    int resultado = 0;

    
    if (respuesta->buffer->size == sizeof(int32_t))
    {
        int32_t status;
        memcpy(&status, respuesta->buffer->stream, sizeof(int32_t));
        log_error(logger, "Swap devolvió error al leer bloque #%u", nro_bloque);
        resultado = -1;
        (void)status;
    }
    else
    {
        memcpy(buffer_destino, respuesta->buffer->stream, swap_block_size);
        log_info(logger, "Lectura de bloque #%u a Swap OK", nro_bloque);
    }

    eliminar_paquete(respuesta);
    pthread_mutex_unlock(&mutex_swap);
    return resultado;
}

int swap_escribir_bloque(uint32_t nro_bloque, void *contenido)
{
    pthread_mutex_lock(&mutex_swap);

    if (fd_swap == -1)
    {
        log_error(logger, "No hay conexión con Swap");
        pthread_mutex_unlock(&mutex_swap);
        return -1;
    }

    uint32_t tam_stream = sizeof(uint32_t) + swap_block_size;
    void *stream = malloc(tam_stream);
    memcpy(stream, &nro_bloque, sizeof(uint32_t));
    memcpy((char *)stream + sizeof(uint32_t), contenido, swap_block_size);

    if (enviar_y_eliminar_paquete(fd_swap, OP_SWAP_ESCRIBIR_BLOQUE, stream, tam_stream) <= 0)
    {
        log_error(logger, "Error al pedir escritura de bloque #%u a Swap", nro_bloque);
        pthread_mutex_unlock(&mutex_swap);
        return -1;
    }

    t_paquete *respuesta = recibir_paquete_socket(fd_swap);
    if (respuesta == NULL)
    {
        log_error(logger, "Swap se desconectó al pedir escritura de bloque #%u", nro_bloque);
        pthread_mutex_unlock(&mutex_swap);
        return -1;
    }

    int32_t status = -1;
    memcpy(&status, respuesta->buffer->stream, sizeof(int32_t));

    if (status == -1)
        log_error(logger, "Swap devolvió error al escribir bloque #%u", nro_bloque);
    else
        log_info(logger, "Escritura de bloque #%u a Swap OK", nro_bloque);

    eliminar_paquete(respuesta);
    pthread_mutex_unlock(&mutex_swap);
    return status;
}
