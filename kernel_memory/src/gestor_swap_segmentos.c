#include "gestor_swap_segmentos.h"

#include <commons/collections/dictionary.h>
#include <commons/string.h>
#include <pthread.h>
#include <stdlib.h>

static t_dictionary *tabla_por_pid = NULL; // pid -> t_list* de t_segmento_swap*
static pthread_mutex_t mutex_tabla = PTHREAD_MUTEX_INITIALIZER;

static void destruir_segmento(void *arg)
{
    t_segmento_swap *segmento = arg;
    if (segmento == NULL)
        return;
    if (segmento->bloques != NULL)
        list_destroy_and_destroy_elements(segmento->bloques, free);
    free(segmento);
}

static void destruir_lista_segmentos(void *arg)
{
    t_list *lista = arg;
    if (lista == NULL)
        return;
    list_destroy_and_destroy_elements(lista, destruir_segmento);
}

void gestor_swap_segmentos_init(void)
{
    pthread_mutex_lock(&mutex_tabla);
    if (tabla_por_pid != NULL)
        dictionary_destroy_and_destroy_elements(tabla_por_pid, destruir_lista_segmentos);
    tabla_por_pid = dictionary_create();
    pthread_mutex_unlock(&mutex_tabla);

    log_info(logger, "Tabla de segmentos en Swap inicializada");
}

void gestor_swap_segmentos_guardar(uint32_t pid, uint32_t indice_segmento,
                                    uint32_t tamanio_real,
                                    const uint32_t *bloques, uint32_t cantidad_bloques)
{
    char *clave = string_itoa((int)pid);
    if (clave == NULL)
        return;

    t_segmento_swap *nuevo = malloc(sizeof(t_segmento_swap));
    if (nuevo == NULL)
    {
        free(clave);
        return;
    }
    nuevo->tamanio_real = tamanio_real;
    nuevo->bloques = list_create();
    for (uint32_t i = 0; i < cantidad_bloques; i++)
    {
        uint32_t *copia = malloc(sizeof(uint32_t));
        if (copia == NULL)
            continue;
        *copia = bloques[i];
        list_add(nuevo->bloques, copia);
    }

    pthread_mutex_lock(&mutex_tabla);

    t_list *lista_pid;
    if (dictionary_has_key(tabla_por_pid, clave))
    {
        lista_pid = dictionary_get(tabla_por_pid, clave);
    }
    else
    {
        lista_pid = list_create();
        dictionary_put(tabla_por_pid, clave, lista_pid);
    }

    if (indice_segmento < (uint32_t)list_size(lista_pid))
    {
        t_segmento_swap *anterior = list_replace(lista_pid, (int)indice_segmento, nuevo);
        destruir_segmento(anterior);
    }
    else
    {
        list_add(lista_pid, nuevo);
    }

    pthread_mutex_unlock(&mutex_tabla);

    log_info(logger, "PID: %u - Segmento #%u guardado en Swap (%u bloques, %u bytes reales)",
              pid, indice_segmento, cantidad_bloques, tamanio_real);

    free(clave);
}

t_list *gestor_swap_segmentos_obtener(uint32_t pid)
{
    char *clave = string_itoa((int)pid);
    if (clave == NULL)
        return NULL;

    t_list *resultado = NULL;

    pthread_mutex_lock(&mutex_tabla);

    if (dictionary_has_key(tabla_por_pid, clave))
    {
        t_list *original = dictionary_get(tabla_por_pid, clave);
        resultado = list_create();

        int cantidad = list_size(original);
        for (int i = 0; i < cantidad; i++)
        {
            t_segmento_swap *orig = list_get(original, i);

            t_segmento_swap *copia = malloc(sizeof(t_segmento_swap));
            copia->tamanio_real = orig->tamanio_real;
            copia->bloques = list_create();

            int cant_bloques = list_size(orig->bloques);
            for (int j = 0; j < cant_bloques; j++)
            {
                uint32_t *bloque_orig = list_get(orig->bloques, j);
                uint32_t *bloque_copia = malloc(sizeof(uint32_t));
                *bloque_copia = *bloque_orig;
                list_add(copia->bloques, bloque_copia);
            }

            list_add(resultado, copia);
        }
    }

    pthread_mutex_unlock(&mutex_tabla);
    free(clave);
    return resultado;
}

void gestor_swap_segmentos_liberar_lista(t_list *lista)
{
    if (lista == NULL)
        return;
    list_destroy_and_destroy_elements(lista, destruir_segmento);
}

void gestor_swap_segmentos_eliminar_pid(uint32_t pid)
{
    char *clave = string_itoa((int)pid);
    if (clave == NULL)
        return;

    pthread_mutex_lock(&mutex_tabla);

    if (dictionary_has_key(tabla_por_pid, clave))
    {
        t_list *lista = dictionary_remove(tabla_por_pid, clave);
        destruir_lista_segmentos(lista);
    }

    pthread_mutex_unlock(&mutex_tabla);

    log_info(logger, "PID: %u - Segmentos eliminados de la tabla de Swap", pid);
    free(clave);
}

void gestor_swap_segmentos_destroy(void)
{
    pthread_mutex_lock(&mutex_tabla);
    if (tabla_por_pid != NULL)
    {
        dictionary_destroy_and_destroy_elements(tabla_por_pid, destruir_lista_segmentos);
        tabla_por_pid = NULL;
    }
    pthread_mutex_unlock(&mutex_tabla);
}
