#include "cliente_io.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

t_list *listado_io = NULL;

static pthread_mutex_t io_global_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t io_cond = PTHREAD_COND_INITIALIZER;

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

    pthread_mutex_lock(&io_global_mutex);
    list_add(listado_io, io);
    pthread_cond_broadcast(&io_cond);
    pthread_mutex_unlock(&io_global_mutex);

    log_info(logger, "## Módulo IO conectado (tipo=%d, fd=%d)", tipo, fd);
}

// Devuelve NULL si no hay ningún módulo del tipo pedido conectado.
// Si hay al menos uno pero está ocupado, bloquea hasta que se libere.
t_io_context *buscar_io_libre(role_code tipo)
{
    pthread_mutex_lock(&io_global_mutex);

    bool tipo_existe = false;
    if (listado_io != NULL)
    {
        for (int i = 0; i < list_size(listado_io); i++)
        {
            t_io_context *io = list_get(listado_io, i);
            if (io->tipo == tipo)
            {
                tipo_existe = true;
                break;
            }
        }
    }

    if (!tipo_existe)
    {
        pthread_mutex_unlock(&io_global_mutex);
        return NULL;
    }

    while (true)
    {
        for (int i = 0; i < list_size(listado_io); i++)
        {
            t_io_context *io = list_get(listado_io, i);
            if (io->tipo == tipo && io->libre)
            {
                io->libre = false;
                pthread_mutex_unlock(&io_global_mutex);
                return io;
            }
        }
        pthread_cond_wait(&io_cond, &io_global_mutex);
    }
}

void liberar_io(t_io_context *io)
{
    pthread_mutex_lock(&io_global_mutex);
    io->libre = true;
    pthread_cond_broadcast(&io_cond);
    pthread_mutex_unlock(&io_global_mutex);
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

// Formato de atender_stdout() en io/src/stdout.c: [pid:u32][largo_texto:u32][texto].
int solicitar_stdout(t_io_context *io, uint32_t pid, char *texto, uint32_t largo)
{
    uint32_t size = sizeof(uint32_t) * 2 + largo;
    void *stream = malloc(size);
    if (stream == NULL)
    {
        log_error(logger, "## (%d) Error al alocar stream para STDOUT", pid);
        return -1;
    }

    memcpy(stream, &pid, sizeof(uint32_t));
    memcpy((char *)stream + sizeof(uint32_t), &largo, sizeof(uint32_t));
    memcpy((char *)stream + sizeof(uint32_t) * 2, texto, largo);

    if (enviar_y_eliminar_paquete(io->fd, OP_STDOUT_REQUEST, stream, size) == -1)
    {
        log_error(logger, "## (%d) Error al enviar pedido de STDOUT al módulo IO", pid);
        return -1;
    }

    t_paquete *respuesta = recibir_paquete_socket(io->fd);
    if (respuesta == NULL || respuesta->codigo_operacion != OP_STDOUT_END)
    {
        log_error(logger, "## (%d) Error al recibir fin de STDOUT del módulo IO", pid);
        eliminar_paquete(respuesta);
        return -1;
    }

    eliminar_paquete(respuesta);
    return 0;
}

// Formato de atender_stdin() en io/src/stdin.c: pide t_peticion_stdin
// {int32_t pid; int32_t cantidad_a_leer;} vía OP_STDIN_REQUEST, y responde
// OP_STDIN_RESPONSE con [pid:int32][cantidad:int32][contenido].
char *solicitar_stdin(t_io_context *io, uint32_t pid, uint32_t cantidad)
{
    int32_t pid_i32 = (int32_t)pid;
    int32_t cantidad_i32 = (int32_t)cantidad;

    uint32_t size = sizeof(int32_t) * 2;
    void *stream = malloc(size);
    if (stream == NULL)
    {
        log_error(logger, "## (%d) Error al alocar stream para STDIN", pid);
        return NULL;
    }

    memcpy(stream, &pid_i32, sizeof(int32_t));
    memcpy((char *)stream + sizeof(int32_t), &cantidad_i32, sizeof(int32_t));

    if (enviar_y_eliminar_paquete(io->fd, OP_STDIN_REQUEST, stream, size) == -1)
    {
        log_error(logger, "## (%d) Error al enviar pedido de STDIN al módulo IO", pid);
        return NULL;
    }

    t_paquete *respuesta = recibir_paquete_socket(io->fd);
    if (respuesta == NULL || respuesta->codigo_operacion != OP_STDIN_RESPONSE ||
        respuesta->buffer->size < sizeof(int32_t) * 2)
    {
        log_error(logger, "## (%d) Error al recibir respuesta de STDIN del módulo IO", pid);
        eliminar_paquete(respuesta);
        return NULL;
    }

    int32_t cantidad_respondida;
    memcpy(&cantidad_respondida, (char *)respuesta->buffer->stream + sizeof(int32_t), sizeof(int32_t));

    if (cantidad_respondida < 0 ||
        respuesta->buffer->size < sizeof(int32_t) * 2 + (uint32_t)cantidad_respondida)
    {
        log_error(logger, "## (%d) Respuesta de STDIN truncada", pid);
        eliminar_paquete(respuesta);
        return NULL;
    }

    char *contenido = malloc(cantidad_respondida);
    if (contenido != NULL)
        memcpy(contenido, (char *)respuesta->buffer->stream + sizeof(int32_t) * 2, cantidad_respondida);

    eliminar_paquete(respuesta);
    return contenido;
}
