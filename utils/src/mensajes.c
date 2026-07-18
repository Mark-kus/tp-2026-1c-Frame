#include "mensajes.h"

int recibir_operacion(int socket_cliente)
{
    int cod_op;
    if (recv(socket_cliente, &cod_op, sizeof(int), MSG_WAITALL) > 0)
        return cod_op;
    else
    {
        return -1;
    }
}

void *recibir_buffer(uint32_t *size, int socket_cliente)
{
    void *buffer;

    if (recv(socket_cliente, size, sizeof(uint32_t), MSG_WAITALL) <= 0)
    {
        log_error(logger, "Error al recibir el tamanio del buffer");
        return NULL;
    }

    // Un payload vacio (size == 0) es legitimo: varios opcodes son de puro aviso y no
    // llevan datos (OP_INFORMAR_COMPACTACION, OP_INFORMAR_CORRUPCION). Devolvemos un
    // buffer de 1 byte en vez de NULL porque recibir_paquete_socket() interpreta
    // stream == NULL como desconexion, y ahi el receptor cerraria el socket mientras
    // el emisor se queda esperando una respuesta que nunca llega.
    if (*size == 0)
        return malloc(1);

    buffer = malloc(*size);
    if (buffer == NULL)
    {
        log_error(logger, "No se pudo reservar memoria para el buffer");
        return NULL;
    }

    if (recv(socket_cliente, buffer, *size, MSG_WAITALL) <= 0)
    {
        log_error(logger, "Error al recibir el contenido del buffer");
        free(buffer);
        return NULL;
    }

    return buffer;
}

/*
 * Crear la estructura de un paquete vacio
 * op_code: codigo de operación que se asignará al paquete para diferenciarlo de otros tipos de mensajes
 * retorna: un puntero a la estructura del paquete creada, o NULL si hubo un error al crearla
 */
t_paquete *crear_paquete(op_code codigo_operacion)
{
    t_paquete *paquete = malloc(sizeof(t_paquete));

    if (paquete == NULL)
        return NULL;

    paquete->buffer = malloc(sizeof(t_buffer));

    if (paquete->buffer == NULL)
    {
        free(paquete);
        return NULL;
    }

    paquete->codigo_operacion = codigo_operacion;

    paquete->buffer->size = 0;
    paquete->buffer->stream = NULL;

    return paquete;
}

t_paquete *recibir_paquete_socket(int socket)
{
    int cod_op = recibir_operacion(socket);

    if (cod_op == -1)
        return NULL;

    t_paquete *paquete = crear_paquete(cod_op);

    if (paquete == NULL)
        return NULL;

    // ACLARACION: le pasamos la direccion del size del buffer para que recibir_buffer pueda asignarle el valor correcto, y luego le asignamos el stream al paquete
    paquete->buffer->stream = recibir_buffer(&(paquete->buffer->size), socket);

    if (paquete->buffer->stream == NULL)
    {
        eliminar_paquete(paquete);
        return NULL;
    }

    return paquete;
}

/*
 * Enviar un paquete por socket
 * socket: descriptor del socket al que se enviará el paquete
 * paquete: direccion de memoria de laestructura t_paquete que contiene el código de operación y el buffer a enviar
 */
int enviar_paquete(int socket, t_paquete *paquete)
{
    int bytes_totales = sizeof(op_code) + sizeof(int) + paquete->buffer->size;
    void *a_enviar = malloc(bytes_totales);
    int offset = 0;

    memcpy((char *)a_enviar + offset, &(paquete->codigo_operacion), sizeof(op_code));
    offset += sizeof(op_code);

    memcpy((char *)a_enviar + offset, &(paquete->buffer->size), sizeof(int));
    offset += sizeof(int);

    memcpy((char *)a_enviar + offset, paquete->buffer->stream, paquete->buffer->size);

    int enviados = 0;

    while (enviados < bytes_totales)
    {
        int r = send(socket, (char *)a_enviar + enviados, bytes_totales - enviados, 0);

        if (r <= 0)
        {
            free(a_enviar);
            return -1;
        }

        enviados += r;
    }

    free(a_enviar);

    return enviados;
}

/*
 * Liberar la memoria de un paquete
 * paquete: direccion de memoria de laestructura t_paquete que contiene el código de operación y el buffer a enviar
 */
void eliminar_paquete(t_paquete *paquete)
{
    if (paquete == NULL)
        return;

    if (paquete->buffer != NULL)
    {
        if (paquete->buffer->stream != NULL)
            free(paquete->buffer->stream);

        free(paquete->buffer);
    }

    free(paquete);
}

// Helpers de conveniencia
t_paquete *crear_paquete_con_stream(op_code codigo_operacion, void *stream, uint32_t size)
{
    t_paquete *paquete = crear_paquete(codigo_operacion);
    if (paquete == NULL)
    {
        return NULL;
    }

    paquete->buffer->size = size;
    paquete->buffer->stream = stream;

    return paquete;
}

int enviar_y_eliminar_paquete(int socket, op_code codigo_operacion, void *stream, uint32_t size)
{
    t_paquete *paquete = crear_paquete_con_stream(codigo_operacion, stream, size);
    if (paquete == NULL)
    {
        log_error(logger, "No se pudo crear paquete para enviar op=%d size=%u", codigo_operacion, size);
        if (stream)
            free(stream);
        return -1;
    }

    int res = enviar_paquete(socket, paquete);

    eliminar_paquete(paquete);

    return res;
}