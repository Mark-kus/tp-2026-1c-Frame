#include "km_stick_io.h"
#include <structs.h>
#include <mensajes.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>


static pthread_mutex_t mutex_io_sticks = PTHREAD_MUTEX_INITIALIZER;

// [direccion_local][cantidad] de atender_sock.c.
static void *leer_de_stick(t_stick *stick, uint32_t direccion_local, uint32_t cantidad)
{
    void *stream = malloc(sizeof(uint32_t) * 2);
    memcpy(stream, &direccion_local, sizeof(uint32_t));
    memcpy((char *)stream + sizeof(uint32_t), &cantidad, sizeof(uint32_t));

    if (enviar_y_eliminar_paquete(stick->fd, OP_MEMORY_READ, stream, sizeof(uint32_t) * 2) <= 0)
    {
        log_error(logger, "Error al pedir lectura al stick %s:%d", stick->ip, stick->puerto);
        return NULL;
    }

    t_paquete *respuesta = recibir_paquete_socket(stick->fd);
    if (respuesta == NULL || respuesta->codigo_operacion != OP_OK || respuesta->buffer->size != cantidad)
    {
        log_error(logger, "Respuesta invalida del stick %s:%d al leer", stick->ip, stick->puerto);
        if (respuesta != NULL)
            eliminar_paquete(respuesta);
        return NULL;
    }

    void *datos = malloc(cantidad);
    memcpy(datos, respuesta->buffer->stream, cantidad);
    eliminar_paquete(respuesta);

    return datos;
}


static int escribir_en_stick(t_stick *stick, uint32_t direccion_local, uint32_t cantidad, const void *datos)
{
    uint32_t tam_stream = sizeof(uint32_t) * 2 + cantidad;
    void *stream = malloc(tam_stream);
    memcpy(stream, &direccion_local, sizeof(uint32_t));
    memcpy((char *)stream + sizeof(uint32_t), &cantidad, sizeof(uint32_t));
    memcpy((char *)stream + sizeof(uint32_t) * 2, datos, cantidad);

    if (enviar_y_eliminar_paquete(stick->fd, OP_MEMORY_WRITE, stream, tam_stream) <= 0)
    {
        log_error(logger, "Error al pedir escritura al stick %s:%d", stick->ip, stick->puerto);
        return -1;
    }

    t_paquete *respuesta = recibir_paquete_socket(stick->fd);
    if (respuesta == NULL || respuesta->codigo_operacion != OP_OK)
    {
        log_error(logger, "Respuesta invalida del stick %s:%d al escribir", stick->ip, stick->puerto);
        if (respuesta != NULL)
            eliminar_paquete(respuesta);
        return -1;
    }

    eliminar_paquete(respuesta);
    return 0;
}

void *km_leer_rango_global(t_list *tabla_sticks, uint32_t base_global, uint32_t tamanio)
{
    pthread_mutex_lock(&mutex_io_sticks);

    void *resultado = malloc(tamanio);
    uint32_t leidos = 0;
    int error = 0;

    while (leidos < tamanio && !error)
    {
        uint32_t global_actual = base_global + leidos;
        t_stick *stick = buscar_stick_por_rango(tabla_sticks, (int)global_actual);

        if (stick == NULL)
        {
            log_error(logger, "Dirección global %u fuera de rango de los sticks", global_actual);
            error = 1;
            break;
        }

        uint32_t offset_local = global_actual - stick->base_global;
        uint32_t espacio_en_stick = (stick->base_global + stick->tamanio) - global_actual;
        uint32_t a_leer = tamanio - leidos;
        if (a_leer > espacio_en_stick)
            a_leer = espacio_en_stick;

        void *parcial = leer_de_stick(stick, offset_local, a_leer);
        if (parcial == NULL)
        {
            error = 1;
            break;
        }

        memcpy((char *)resultado + leidos, parcial, a_leer);
        free(parcial);
        leidos += a_leer;
    }

    pthread_mutex_unlock(&mutex_io_sticks);

    if (error)
    {
        free(resultado);
        return NULL;
    }

    return resultado;
}

int km_escribir_rango_global(t_list *tabla_sticks, uint32_t base_global, uint32_t tamanio, const void *datos)
{
    pthread_mutex_lock(&mutex_io_sticks);

    uint32_t escritos = 0;
    int error = 0;

    while (escritos < tamanio && !error)
    {
        uint32_t global_actual = base_global + escritos;
        t_stick *stick = buscar_stick_por_rango(tabla_sticks, (int)global_actual);

        if (stick == NULL)
        {
            log_error(logger, "Dirección global %u fuera de rango de los sticks", global_actual);
            error = 1;
            break;
        }

        uint32_t offset_local = global_actual - stick->base_global;
        uint32_t espacio_en_stick = (stick->base_global + stick->tamanio) - global_actual;
        uint32_t a_escribir = tamanio - escritos;
        if (a_escribir > espacio_en_stick)
            a_escribir = espacio_en_stick;

        if (escribir_en_stick(stick, offset_local, a_escribir, (const char *)datos + escritos) == -1)
        {
            error = 1;
            break;
        }

        escritos += a_escribir;
    }

    pthread_mutex_unlock(&mutex_io_sticks);

    return error ? -1 : 0;
}
