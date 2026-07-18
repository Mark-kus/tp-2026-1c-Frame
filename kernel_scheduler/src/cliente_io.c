#include "cliente_io.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

t_list *listado_io = NULL;

void iniciar_io_registro(void)
{
    if (listado_io == NULL)
        listado_io = list_create();
}

void agregar_io(int fd, role_code tipo)
{
    t_io_context *io = malloc(sizeof(t_io_context));
    if (io == NULL)
    {
        log_error(logger, "No se pudo alocar contexto de IO");
        close(fd);
        return;
    }

    io->fd = fd;
    io->tipo = tipo;
    io->libre = true;
    pthread_mutex_init(&io->mutex, NULL);

    list_add(listado_io, io);

    log_info(logger, "## Módulo IO conectado (tipo=%d, fd=%d)", tipo, fd);
}

t_io_context *buscar_io_libre(role_code tipo)
{
    if (listado_io == NULL)
        return NULL;

    for (int i = 0; i < list_size(listado_io); i++)
    {
        t_io_context *io = list_get(listado_io, i);

        pthread_mutex_lock(&io->mutex);

        if (io->tipo == tipo && io->libre)
        {
            io->libre = false;
            pthread_mutex_unlock(&io->mutex);
            return io;
        }

        pthread_mutex_unlock(&io->mutex);
    }

    return NULL;
}

void liberar_io(t_io_context *io)
{
    pthread_mutex_lock(&io->mutex);
    io->libre = true;
    pthread_mutex_unlock(&io->mutex);
}

int solicitar_sleep(t_io_context *io, uint32_t pid, uint32_t tiempo_sleep)
{
    uint32_t size = sizeof(uint32_t) * 2;
    void *stream = malloc(size);
    if (stream == NULL)
    {
        log_error(logger, "## (%d) Error al alocar stream para SLEEP", pid);
        return -1;
    }

    memcpy(stream, &pid, sizeof(uint32_t));
    memcpy((char *)stream + sizeof(uint32_t), &tiempo_sleep, sizeof(uint32_t));

    if (enviar_y_eliminar_paquete(io->fd, OP_SLEEP_REQUEST, stream, size) == -1)
    {
        log_error(logger, "## (%d) Error al enviar pedido de SLEEP al módulo IO", pid);
        return -1;
    }

    t_paquete *respuesta = recibir_paquete_socket(io->fd);
    if (respuesta == NULL || respuesta->codigo_operacion != OP_SLEEP_END)
    {
        log_error(logger, "## (%d) Error al recibir fin de SLEEP del módulo IO", pid);
        eliminar_paquete(respuesta);
        return -1;
    }

    eliminar_paquete(respuesta);
    return 0;
}
