#include "cliente_io.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

t_list *listado_io = NULL;

void iniciar_io_registro(void)
{
    if (listado_io == NULL)
        listado_io = list_create();
    int fd_conexion = *((int *)fd_conexion_ptr);

    t_peticion_stdin peticion;
    peticion.pid = 1;
    peticion.cantidad_a_leer = 10;

    t_paquete paquete_peticion_stdin;
    paquete_peticion_stdin.codigo_operacion = OP_STDIN_REQUEST;
    paquete_peticion_stdin.buffer = malloc(sizeof(t_buffer));
    paquete_peticion_stdin.buffer->size = sizeof(t_peticion_stdin);
    paquete_peticion_stdin.buffer->stream = malloc(paquete_peticion_stdin.buffer->size);
    memcpy(paquete_peticion_stdin.buffer->stream, &peticion, sizeof(t_peticion_stdin));

    int bytes = enviar_paquete(fd_conexion, &paquete_peticion_stdin);

    if (bytes <= 0)
    {
        log_error(logger, "Error al enviar");
        close(fd_conexion);
        return NULL;
    }

    // ahora esperar respuesta del IO
    // recv(...)

    t_paquete *paquete_respuesta = recibir_paquete_socket(fd_conexion);

    if (paquete_respuesta == NULL)
    {
        log_error(logger, "Error al recibir respuesta del IO");

        close(fd_conexion);

        return NULL;
    }

    if (bytes <= 0)
    {
        log_error(logger, "Error al recibir respuesta del IO");
        eliminar_paquete(paquete_respuesta);
        close(fd_conexion);
        return NULL;
    }

    int offset = 0;

    int pid;
    int cantidad;

    memcpy(&pid, (char *)paquete_respuesta->buffer->stream + offset, sizeof(int));
    offset += sizeof(int);

    memcpy(&cantidad, (char *)paquete_respuesta->buffer->stream + offset, sizeof(int));
    offset += sizeof(int);

    char *mensaje = malloc(cantidad + 1);

    memcpy(mensaje, (char *)paquete_respuesta->buffer->stream + offset, cantidad);

    mensaje[cantidad] = '\0';

    log_info(logger, "## PID: %d - Mensaje recibido: %s", pid, mensaje);

    free(mensaje);
    eliminar_paquete(paquete_respuesta);

    return NULL;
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
    paquete_peticion_stdout->buffer->size = sizeof(uint32_t) * 2 + largo_texto;
    paquete_peticion_stdout->buffer->stream = malloc(paquete_peticion_stdout->buffer->size);

    int offset = 0;
    memcpy(paquete_peticion_stdout->buffer->stream + offset, &pid, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(paquete_peticion_stdout->buffer->stream + offset, &largo_texto, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy(paquete_peticion_stdout->buffer->stream + offset, texto, largo_texto);

    enviar_paquete(fd_conexion, paquete_peticion_stdout);

    eliminar_paquete(paquete_peticion_stdout);

    return NULL;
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

    enviar_paquete(fd_conexion, paquete_peticion_sleep);

    eliminar_paquete(paquete_peticion_sleep);

    return NULL;
}

void *solicitar_io(void *fd_conexion_ptr)
{
    // El handshake y el despacho por rol (ROLE_CPU vs ROLE_IO_*) ya se
    // resolvieron en el accept loop de main.c antes de crear este hilo:
    // acá solo llegan conexiones de IO.
    log_info(logger, "## Cliente IO conectado al scheduler");

    int pid = 0; // TODO: obtener el PID del paquete

    log_info(logger, "## PID: %d Inicio de IO\n", pid);

    // TODO: aca deberia haber un switch que lea los codigos de operacion y ejecute la funcion correspondiente (atender_stdin, atender_stdout, atender_sleep)
    // solicitar_sleep(fd_conexion_ptr);
    solicitar_stdout(fd_conexion_ptr);
    // solicitar_stdin(fd_conexion_ptr);

    log_info(logger, "## PID: %d Fin de IO\n", pid);

    free(fd_conexion_ptr);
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
