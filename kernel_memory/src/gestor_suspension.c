#include "gestor_suspension.h"
#include "gestor_segmentos.h"
#include "gestor_sticks.h"
#include "gestor_swap.h"

#include <commons/string.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

extern t_list *tabla_de_segmentos;
extern t_list *tabla_de_sticks;
extern t_algoritmo ALLOCATION_STRATEGY;

// Un segmento que hoy vive en swap en vez de en los sticks.
typedef struct
{
    uint32_t sid;
    uint32_t tamanio;
    uint32_t bloque_inicial;
    uint32_t cant_bloques;
} t_segmento_suspendido;

// PID (como string) -> t_list de t_segmento_suspendido*
static t_dictionary *suspendidos_por_pid = NULL;

// Bump allocator: nunca se reusan bloques. Ver el comentario del header.
static uint32_t proximo_bloque_libre = 0;

static pthread_mutex_t mutex_suspension = PTHREAD_MUTEX_INITIALIZER;

void gestor_suspension_init(void)
{
    pthread_mutex_lock(&mutex_suspension);
    if (suspendidos_por_pid == NULL)
        suspendidos_por_pid = dictionary_create();
    proximo_bloque_libre = 0;
    pthread_mutex_unlock(&mutex_suspension);
}

static uint32_t bloques_para(uint32_t tamanio)
{
    if (swap_block_size == 0)
        return 0;
    return (tamanio + swap_block_size - 1) / swap_block_size;
}

bool proceso_esta_suspendido(uint32_t pid)
{
    char *clave = string_itoa((int)pid);
    if (clave == NULL)
        return false;

    pthread_mutex_lock(&mutex_suspension);
    bool suspendido = suspendidos_por_pid != NULL && dictionary_has_key(suspendidos_por_pid, clave);
    pthread_mutex_unlock(&mutex_suspension);

    free(clave);
    return suspendido;
}

int suspender_proceso(uint32_t pid, uint32_t *bytes_liberados)
{
    *bytes_liberados = 0;

    if (swap_block_size == 0)
    {
        log_error(logger, "No se puede suspender el PID %u: swap no está registrado", pid);
        return -1;
    }

    t_list *segmentos = list_create();
    obtener_segmentos_por_pid(tabla_de_segmentos, (int)pid, segmentos);

    if (list_is_empty(segmentos))
    {
        // Un proceso sin segmentos se suspende trivialmente: no hay nada que bajar. Pero
        // IGUAL hay que registrarlo como suspendido, con una lista vacía.
        //
        // Si no se registra, proceso_entra_sin_compactar() y desuspender_proceso() lo
        // buscan en el diccionario, no lo encuentran y fallan: el proceso queda varado en
        // SUSP. READY para siempre. Pasa con cualquier programa que sólo haga SET/SLEEP
        // (PLANI_PRE_1.prc de la cátedra, sin ir más lejos).
        list_destroy(segmentos);

        char *clave = string_itoa((int)pid);
        pthread_mutex_lock(&mutex_suspension);
        if (dictionary_has_key(suspendidos_por_pid, clave))
            list_destroy_and_destroy_elements(dictionary_remove(suspendidos_por_pid, clave), free);
        dictionary_put(suspendidos_por_pid, clave, list_create());
        pthread_mutex_unlock(&mutex_suspension);
        free(clave);

        log_info(logger, "## PID: %u - Suspendido (no tenía segmentos en memoria)", pid);
        return 0;
    }

    t_list *guardados = list_create();

    for (int i = 0; i < list_size(segmentos); i++)
    {
        t_segmento *segmento = list_get(segmentos, i);
        uint32_t cant_bloques = bloques_para((uint32_t)segmento->tamanio);

        void *contenido = malloc(cant_bloques * swap_block_size);
        if (contenido == NULL)
        {
            log_error(logger, "Sin memoria para bajar a swap el segmento %d del PID %u",
                      segmento->id_segmento, pid);
            break;
        }
        memset(contenido, 0, cant_bloques * swap_block_size);

        // Se lee de los sticks el contenido real del segmento...
        if (leer_rango_global(tabla_de_sticks, segmento->base, segmento->tamanio, contenido) != 0)
        {
            free(contenido);
            log_error(logger, "No se pudo leer el segmento %d del PID %u para suspenderlo",
                      segmento->id_segmento, pid);
            break;
        }

        pthread_mutex_lock(&mutex_suspension);
        uint32_t bloque_inicial = proximo_bloque_libre;
        proximo_bloque_libre += cant_bloques;
        pthread_mutex_unlock(&mutex_suspension);

        // ...y se escribe bloque por bloque en swap.
        bool escritura_ok = true;
        for (uint32_t b = 0; b < cant_bloques; b++)
        {
            void *bloque = (char *)contenido + b * swap_block_size;
            if (swap_escribir_bloque(bloque_inicial + b, bloque) != 0)
            {
                log_error(logger, "Error escribiendo el bloque %u de swap (PID %u)", bloque_inicial + b, pid);
                escritura_ok = false;
                break;
            }
        }

        free(contenido);

        if (!escritura_ok)
            break;

        t_segmento_suspendido *guardado = malloc(sizeof(t_segmento_suspendido));
        guardado->sid = (uint32_t)segmento->id_segmento;
        guardado->tamanio = (uint32_t)segmento->tamanio;
        guardado->bloque_inicial = bloque_inicial;
        guardado->cant_bloques = cant_bloques;
        list_add(guardados, guardado);

        *bytes_liberados += (uint32_t)segmento->tamanio;
    }

    bool completo = list_size(guardados) == list_size(segmentos);
    list_destroy(segmentos);

    if (!completo)
    {
        // Si no se pudo bajar todo, no se libera nada: dejar el proceso a medias entre
        // swap y memoria seria peor que no suspenderlo.
        list_destroy_and_destroy_elements(guardados, free);
        *bytes_liberados = 0;
        return -1;
    }

    // Recien con todo el contenido a salvo en swap se liberan los segmentos.
    for (int i = 0; i < list_size(guardados); i++)
    {
        t_segmento_suspendido *guardado = list_get(guardados, i);
        eliminar_segmento_por_ids(tabla_de_segmentos, (int)pid, (int)guardado->sid);
    }

    char *clave = string_itoa((int)pid);
    pthread_mutex_lock(&mutex_suspension);
    if (dictionary_has_key(suspendidos_por_pid, clave))
        list_destroy_and_destroy_elements(dictionary_remove(suspendidos_por_pid, clave), free);
    dictionary_put(suspendidos_por_pid, clave, guardados);
    pthread_mutex_unlock(&mutex_suspension);
    free(clave);

    log_info(logger, "## PID: %u - Suspendido a SWAP - Bytes liberados: %u", pid, *bytes_liberados);
    return 0;
}

bool proceso_entra_sin_compactar(uint32_t pid, uint32_t *bytes_requeridos)
{
    *bytes_requeridos = 0;

    char *clave = string_itoa((int)pid);
    if (clave == NULL)
        return false;

    pthread_mutex_lock(&mutex_suspension);
    t_list *guardados = suspendidos_por_pid != NULL ? dictionary_get(suspendidos_por_pid, clave) : NULL;
    pthread_mutex_unlock(&mutex_suspension);
    free(clave);

    if (guardados == NULL)
        return false;

    if (list_is_empty(guardados))
        return true;

    uint32_t memoria_total = 0;
    calcular_memoria_total(tabla_de_sticks, &memoria_total);

    // Se simula la reserva sobre una copia de la tabla, para no tocar la real. Los
    // segmentos ficticios se agregan a la copia asi el hueco elegido para uno no se
    // vuelve a ofrecer para el siguiente.
    t_list *simulada = list_create();
    for (int i = 0; i < list_size(tabla_de_segmentos); i++)
    {
        t_segmento *original = list_get(tabla_de_segmentos, i);
        t_segmento *copia = malloc(sizeof(t_segmento));
        *copia = *original;
        list_add(simulada, copia);
    }

    bool entra = true;
    for (int i = 0; i < list_size(guardados); i++)
    {
        t_segmento_suspendido *guardado = list_get(guardados, i);
        *bytes_requeridos += guardado->tamanio;

        int base = buscar_base_libre(simulada, (int)guardado->tamanio, (int)memoria_total, ALLOCATION_STRATEGY);
        if (base == -1)
        {
            entra = false;
            break;
        }

        t_segmento *ficticio = malloc(sizeof(t_segmento));
        ficticio->pid = (int)pid;
        ficticio->id_segmento = (int)guardado->sid;
        ficticio->base = base;
        ficticio->tamanio = (int)guardado->tamanio;
        list_add(simulada, ficticio);
    }

    list_destroy_and_destroy_elements(simulada, free);
    return entra;
}

int desuspender_proceso(uint32_t pid)
{
    char *clave = string_itoa((int)pid);
    if (clave == NULL)
        return -1;

    pthread_mutex_lock(&mutex_suspension);
    t_list *guardados = suspendidos_por_pid != NULL ? dictionary_get(suspendidos_por_pid, clave) : NULL;
    pthread_mutex_unlock(&mutex_suspension);

    if (guardados == NULL)
    {
        log_error(logger, "Se pidió des-suspender el PID %u pero no está suspendido", pid);
        free(clave);
        return -1;
    }

    uint32_t memoria_total = 0;
    calcular_memoria_total(tabla_de_sticks, &memoria_total);

    // --- Primera pasada: reservar lugar para TODOS los segmentos ---
    t_list *reservados = list_create();
    bool entraron_todos = true;

    for (int i = 0; i < list_size(guardados); i++)
    {
        t_segmento_suspendido *guardado = list_get(guardados, i);

        int base = buscar_base_libre(tabla_de_segmentos, (int)guardado->tamanio,
                                     (int)memoria_total, ALLOCATION_STRATEGY);
        if (base == -1)
        {
            entraron_todos = false;
            break;
        }

        agregar_segmento(tabla_de_segmentos, (int)pid, (int)guardado->sid, base, (int)guardado->tamanio);
        list_add(reservados, guardado);
    }

    if (!entraron_todos)
    {
        // Rollback de lo ya reservado: el proceso sigue suspendido, entero.
        for (int i = 0; i < list_size(reservados); i++)
        {
            t_segmento_suspendido *guardado = list_get(reservados, i);
            eliminar_segmento_por_ids(tabla_de_segmentos, (int)pid, (int)guardado->sid);
        }
        list_destroy(reservados);
        free(clave);
        log_info(logger, "## PID: %u - No entra en memoria sin compactar; sigue suspendido", pid);
        return -1;
    }

    // --- Segunda pasada: recien ahora se traen los datos de swap ---
    t_list *segmentos_en_memoria = list_create();
    obtener_segmentos_por_pid(tabla_de_segmentos, (int)pid, segmentos_en_memoria);

    uint32_t bytes_restaurados = 0;

    for (int i = 0; i < list_size(reservados); i++)
    {
        t_segmento_suspendido *guardado = list_get(reservados, i);

        // Se busca la base que le acaba de tocar a este sid.
        int base = -1;
        for (int j = 0; j < list_size(segmentos_en_memoria); j++)
        {
            t_segmento *segmento = list_get(segmentos_en_memoria, j);
            if (segmento->id_segmento == (int)guardado->sid)
            {
                base = segmento->base;
                break;
            }
        }

        if (base == -1)
            continue;

        void *contenido = malloc(guardado->cant_bloques * swap_block_size);
        if (contenido == NULL)
            continue;

        bool lectura_ok = true;
        for (uint32_t b = 0; b < guardado->cant_bloques; b++)
        {
            void *bloque = (char *)contenido + b * swap_block_size;
            if (swap_leer_bloque(guardado->bloque_inicial + b, bloque) != 0)
            {
                log_error(logger, "Error leyendo el bloque %u de swap (PID %u)",
                          guardado->bloque_inicial + b, pid);
                lectura_ok = false;
                break;
            }
        }

        if (lectura_ok)
        {
            if (escribir_rango_global(tabla_de_sticks, base, (int)guardado->tamanio, contenido) == 0)
                bytes_restaurados += guardado->tamanio;
            else
                log_error(logger, "No se pudo restaurar el segmento %u del PID %u", guardado->sid, pid);
        }

        free(contenido);
    }

    list_destroy(segmentos_en_memoria);
    list_destroy(reservados);

    pthread_mutex_lock(&mutex_suspension);
    t_list *a_liberar = dictionary_remove(suspendidos_por_pid, clave);
    pthread_mutex_unlock(&mutex_suspension);
    if (a_liberar != NULL)
        list_destroy_and_destroy_elements(a_liberar, free);

    free(clave);

    log_info(logger, "## PID: %u - Des-suspendido desde SWAP - Bytes restaurados: %u", pid, bytes_restaurados);
    return 0;
}

void gestor_suspension_destroy(void)
{
    pthread_mutex_lock(&mutex_suspension);
    if (suspendidos_por_pid != NULL)
    {
        t_list *listas = dictionary_elements(suspendidos_por_pid);
        for (int i = 0; i < list_size(listas); i++)
            list_destroy_and_destroy_elements(list_get(listas, i), free);
        list_destroy(listas);
        dictionary_destroy(suspendidos_por_pid);
        suspendidos_por_pid = NULL;
    }
    pthread_mutex_unlock(&mutex_suspension);
}
