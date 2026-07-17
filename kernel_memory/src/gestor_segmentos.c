#include "gestor_segmentos.h"

#include <commons/collections/list.h>
#include <commons/string.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

// Tabla por PID
static t_dictionary *tablas_por_pid = NULL;
static pthread_mutex_t mutex_tablas = PTHREAD_MUTEX_INITIALIZER;

// Layout global
static uint32_t tam_max_segmento_global = 0;
static t_list *sticks_registrados = NULL; // lista de uint32_t*
static pthread_mutex_t mutex_layout = PTHREAD_MUTEX_INITIALIZER;

static void destruir_tabla(void *arg)
{
    t_tabla_segmentos *tabla = arg;
    if (tabla == NULL)
        return;
    if (tabla->entradas != NULL)
        free(tabla->entradas);
    free(tabla);
}

void gestor_segmentos_init(uint32_t tam_max_segmento)
{
    pthread_mutex_lock(&mutex_tablas);
    if (tablas_por_pid != NULL)
        dictionary_destroy_and_destroy_elements(tablas_por_pid, destruir_tabla);
    tablas_por_pid = dictionary_create();
    pthread_mutex_unlock(&mutex_tablas);

    pthread_mutex_lock(&mutex_layout);
    tam_max_segmento_global = tam_max_segmento;
    if (sticks_registrados != NULL)
        list_destroy_and_destroy_elements(sticks_registrados, free);
    sticks_registrados = list_create();
    pthread_mutex_unlock(&mutex_layout);

    log_info(logger, "Gestor de segmentos inicializado (TAM_MAX_SEGMENTO=%u)", tam_max_segmento);
}

t_tabla_segmentos gestor_segmentos_obtener(uint32_t pid)
{
    t_tabla_segmentos resultado = {.entradas = NULL, .cantidad = 0};

    char *clave = string_itoa((int)pid);
    if (clave == NULL)
        return resultado;

    pthread_mutex_lock(&mutex_tablas);

    if (dictionary_has_key(tablas_por_pid, clave))
    {
        t_tabla_segmentos *almacenada = dictionary_get(tablas_por_pid, clave);
        resultado.cantidad = almacenada->cantidad;
        if (almacenada->cantidad > 0 && almacenada->entradas != NULL)
        {
            resultado.entradas = malloc(sizeof(t_entrada_segmento) * almacenada->cantidad);
            if (resultado.entradas != NULL)
                memcpy(resultado.entradas, almacenada->entradas,
                       sizeof(t_entrada_segmento) * almacenada->cantidad);
            else
                resultado.cantidad = 0;
        }
    }
    else
    {
        // Inicialización lazy: tabla vacía persistente
        t_tabla_segmentos *nueva = malloc(sizeof(t_tabla_segmentos));
        if (nueva != NULL)
        {
            nueva->entradas = NULL;
            nueva->cantidad = 0;
            dictionary_put(tablas_por_pid, clave, nueva);
            log_info(logger, "PID: %u - Tabla de segmentos inicializada vacía", pid);
        }
    }

    pthread_mutex_unlock(&mutex_tablas);
    free(clave);
    return resultado;
}

void gestor_segmentos_guardar(uint32_t pid, const t_entrada_segmento *entradas, uint32_t cantidad)
{
    char *clave = string_itoa((int)pid);
    if (clave == NULL)
        return;

    t_tabla_segmentos *copia = malloc(sizeof(t_tabla_segmentos));
    if (copia == NULL)
    {
        free(clave);
        return;
    }
    copia->cantidad = cantidad;
    if (cantidad > 0 && entradas != NULL)
    {
        copia->entradas = malloc(sizeof(t_entrada_segmento) * cantidad);
        if (copia->entradas == NULL)
        {
            free(copia);
            free(clave);
            return;
        }
        memcpy(copia->entradas, entradas, sizeof(t_entrada_segmento) * cantidad);
    }
    else
    {
        copia->entradas = NULL;
    }

    pthread_mutex_lock(&mutex_tablas);

    if (dictionary_has_key(tablas_por_pid, clave))
    {
        t_tabla_segmentos *anterior = dictionary_remove(tablas_por_pid, clave);
        destruir_tabla(anterior);
    }
    dictionary_put(tablas_por_pid, clave, copia);

    pthread_mutex_unlock(&mutex_tablas);

    log_info(logger, "PID: %u - Tabla de segmentos actualizada (%u entradas)", pid, cantidad);
    free(clave);
}

void gestor_segmentos_destroy(void)
{
    pthread_mutex_lock(&mutex_tablas);
    if (tablas_por_pid != NULL)
    {
        dictionary_destroy_and_destroy_elements(tablas_por_pid, destruir_tabla);
        tablas_por_pid = NULL;
    }
    pthread_mutex_unlock(&mutex_tablas);

    pthread_mutex_lock(&mutex_layout);
    if (sticks_registrados != NULL)
    {
        list_destroy_and_destroy_elements(sticks_registrados, free);
        sticks_registrados = NULL;
    }
    tam_max_segmento_global = 0;
    pthread_mutex_unlock(&mutex_layout);
}

// ============================================================================
// LAYOUT GLOBAL
// ============================================================================

uint32_t gestor_segmentos_get_tam_max(void)
{
    pthread_mutex_lock(&mutex_layout);
    uint32_t v = tam_max_segmento_global;
    pthread_mutex_unlock(&mutex_layout);
    return v;
}

void gestor_segmentos_registrar_stick(uint32_t size_bytes)
{
    uint32_t *copia = malloc(sizeof(uint32_t));
    if (copia == NULL)
        return;
    *copia = size_bytes;

    pthread_mutex_lock(&mutex_layout);
    if (sticks_registrados == NULL)
        sticks_registrados = list_create();
    list_add(sticks_registrados, copia);
    int idx = list_size(sticks_registrados) - 1;
    pthread_mutex_unlock(&mutex_layout);

    log_info(logger, "Stick %d registrado (size=%u bytes)", idx, size_bytes);
}

uint32_t *gestor_segmentos_get_sticks(uint32_t *out_cantidad)
{
    pthread_mutex_lock(&mutex_layout);
    uint32_t cantidad = sticks_registrados != NULL ? (uint32_t)list_size(sticks_registrados) : 0;
    if (cantidad == 0)
    {
        pthread_mutex_unlock(&mutex_layout);
        if (out_cantidad)
            *out_cantidad = 0;
        return NULL;
    }

    uint32_t *arr = malloc(cantidad * sizeof(uint32_t));
    if (arr == NULL)
    {
        pthread_mutex_unlock(&mutex_layout);
        if (out_cantidad)
            *out_cantidad = 0;
        return NULL;
    }

    for (uint32_t i = 0; i < cantidad; i++)
        arr[i] = *(uint32_t *)list_get(sticks_registrados, i);

    pthread_mutex_unlock(&mutex_layout);
    if (out_cantidad)
        *out_cantidad = cantidad;
    return arr;
}
