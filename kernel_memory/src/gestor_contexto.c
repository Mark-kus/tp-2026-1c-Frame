#include "gestor_contexto.h"

#include <commons/string.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

static t_dictionary *contextos_por_pid = NULL;
static pthread_mutex_t mutex_contextos = PTHREAD_MUTEX_INITIALIZER;

void gestor_contexto_init(void)
{
    pthread_mutex_lock(&mutex_contextos);
    if (contextos_por_pid != NULL)
        dictionary_destroy_and_destroy_elements(contextos_por_pid, free);
    contextos_por_pid = dictionary_create();
    pthread_mutex_unlock(&mutex_contextos);
}

void gestor_contexto_guardar(uint32_t pid, t_registros registros)
{
    char *clave = string_itoa((int)pid);
    if (clave == NULL)
        return;

    t_registros *copia = malloc(sizeof(t_registros));
    if (copia == NULL)
    {
        free(clave);
        return;
    }
    *copia = registros;

    pthread_mutex_lock(&mutex_contextos);

    if (dictionary_has_key(contextos_por_pid, clave))
        free(dictionary_remove(contextos_por_pid, clave));

    dictionary_put(contextos_por_pid, clave, copia);

    pthread_mutex_unlock(&mutex_contextos);

    log_info(logger, "PID: %u - Contexto guardado (PC=%u)", pid, registros.PC);
    free(clave);
}

// Devuelve el contexto del PID; si no existe, devuelve registros en cero e inicializa la entrada.
t_registros gestor_contexto_obtener(uint32_t pid)
{
    char *clave = string_itoa((int)pid);
    t_registros resultado;
    memset(&resultado, 0, sizeof(t_registros));

    if (clave == NULL)
        return resultado;

    pthread_mutex_lock(&mutex_contextos);

    if (dictionary_has_key(contextos_por_pid, clave))
    {
        t_registros *almacenado = dictionary_get(contextos_por_pid, clave);
        resultado = *almacenado;
        pthread_mutex_unlock(&mutex_contextos);
    }
    else
    {
        // Primera vez para este PID: inicializar en cero y persistir
        t_registros *nuevo = malloc(sizeof(t_registros));
        if (nuevo != NULL)
        {
            memset(nuevo, 0, sizeof(t_registros));
            dictionary_put(contextos_por_pid, clave, nuevo);
        }
        pthread_mutex_unlock(&mutex_contextos);
        log_info(logger, "PID: %u - Contexto nuevo inicializado en cero", pid);
    }

    free(clave);
    return resultado;
}

void gestor_contexto_liberar(uint32_t pid)
{
    char *clave = string_itoa((int)pid);
    if (clave == NULL)
        return;

    pthread_mutex_lock(&mutex_contextos);
    if (contextos_por_pid != NULL && dictionary_has_key(contextos_por_pid, clave))
        free(dictionary_remove(contextos_por_pid, clave));
    pthread_mutex_unlock(&mutex_contextos);

    free(clave);
}

void gestor_contexto_destroy(void)
{
    pthread_mutex_lock(&mutex_contextos);
    if (contextos_por_pid != NULL)
    {
        dictionary_destroy_and_destroy_elements(contextos_por_pid, free);
        contextos_por_pid = NULL;
    }
    pthread_mutex_unlock(&mutex_contextos);
}
