#include "memoria.h"

// Verficiar que el rango especificado es valido

static int rango_valido(t_memoria_stick *memoria, uint32_t direccion_fisica, uint32_t cantidad_bytes)
{
    uint64_t fin = (uint64_t)direccion_fisica + (uint64_t)cantidad_bytes;
    return fin <= memoria->size_bytes;
}

// Crear espacio de memoria, simulando ser un stick

t_memoria_stick *memoria_stick_crear(uint32_t size_bytes, uint32_t memory_delay_ms)
{
    t_memoria_stick *memoria = malloc(sizeof(t_memoria_stick));
    if (memoria == NULL)
    {
        log_error(logger, "No se pudo reservar la estructura de memoria stick");
        return NULL;
    }

    memoria->base = malloc(size_bytes);
    if (memoria->base == NULL)
    {
        log_error(logger, "No se pudo reservar %u bytes para la memoria simulada", size_bytes);
        free(memoria);
        return NULL;
    }

    memset(memoria->base, 0, size_bytes);
    memoria->size_bytes = size_bytes;
    memoria->memory_delay_ms = memory_delay_ms;

    if (pthread_mutex_init(&memoria->mutex, NULL) != 0)
    {
        log_error(logger, "No se pudo inicializar el mutex de memoria");
        free(memoria->base);
        free(memoria);
        return NULL;
    }

    return memoria;
}

// Liberar espacio de memoria

void memoria_stick_destruir(t_memoria_stick *memoria)
{
    if (memoria == NULL)
    {
        return;
    }

    pthread_mutex_destroy(&memoria->mutex);
    free(memoria->base);
    free(memoria);
}

// Escribir en el espacio de memoria

int memoria_stick_escribir(t_memoria_stick *memoria, uint32_t direccion_fisica, uint32_t cantidad_bytes, const void *datos)
{
    if (memoria == NULL || (cantidad_bytes > 0 && datos == NULL))
    {
        log_error(logger, "Solicitud de escritura invalida");
        return -1;
    }

    if (!rango_valido(memoria, direccion_fisica, cantidad_bytes))
    {
        log_error(logger, "Escritura fuera de rango. direccion=%u tamanio=%u capacidad=%u",
                  direccion_fisica, cantidad_bytes, memoria->size_bytes);
        return -1;
    }

    usleep((useconds_t)memoria->memory_delay_ms * 1000);

    if (pthread_mutex_lock(&memoria->mutex) != 0)
    {
        log_error(logger, "No se pudo tomar mutex para escritura");
        return -1;
    }

    memcpy((char *)memoria->base + direccion_fisica, datos, cantidad_bytes);
    pthread_mutex_unlock(&memoria->mutex);

    log_info(logger, "## Escritura de %u bytes", cantidad_bytes);

    return 0;
}

// Leer en el espacio de memoria

int memoria_stick_leer(t_memoria_stick *memoria, uint32_t direccion_fisica, uint32_t cantidad_bytes, void **datos_leidos)
{
    if (memoria == NULL || datos_leidos == NULL)
    {
        log_error(logger, "Solicitud de lectura invalida");
        return -1;
    }

    if (!rango_valido(memoria, direccion_fisica, cantidad_bytes))
    {
        log_error(logger, "Lectura fuera de rango. direccion=%u tamanio=%u capacidad=%u",
                  direccion_fisica, cantidad_bytes, memoria->size_bytes);
        return -1;
    }

    size_t bytes_alloc = (cantidad_bytes > 0) ? cantidad_bytes : 1;
    void *copia = malloc(bytes_alloc);
    if (copia == NULL)
    {
        log_error(logger, "No se pudo reservar buffer para lectura");
        return -1;
    }

    usleep((useconds_t)memoria->memory_delay_ms * 1000);

    if (pthread_mutex_lock(&memoria->mutex) != 0)
    {
        log_error(logger, "No se pudo tomar mutex para lectura");
        free(copia);
        return -1;
    }

    memcpy(copia, (char *)memoria->base + direccion_fisica, cantidad_bytes);
    pthread_mutex_unlock(&memoria->mutex);

    log_info(logger, "## Lectura de %u bytes", cantidad_bytes);

    *datos_leidos = copia;

    return 0;
}
