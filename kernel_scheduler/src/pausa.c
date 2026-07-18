#include "pausa.h"
#include <pthread.h>

// --- Trabajo disponible ---------------------------------------------------

static pthread_mutex_t mutex_planificador = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cond_planificador = PTHREAD_COND_INITIALIZER;
static bool hay_trabajo = false;

void notificar_planificador(void)
{
    pthread_mutex_lock(&mutex_planificador);
    hay_trabajo = true;
    pthread_cond_signal(&cond_planificador);
    pthread_mutex_unlock(&mutex_planificador);
}

void esperar_trabajo(void)
{
    pthread_mutex_lock(&mutex_planificador);
    while (!hay_trabajo)
        pthread_cond_wait(&cond_planificador, &mutex_planificador);

    // Se consume el aviso: si mientras despachamos aparece trabajo nuevo, quien
    // lo genere vuelve a levantar la bandera y no perdemos la vuelta.
    hay_trabajo = false;
    pthread_mutex_unlock(&mutex_planificador);
}

// --- Pausa y desalojos ----------------------------------------------------

static pthread_mutex_t mutex_pausa = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cond_pausa = PTHREAD_COND_INITIALIZER;
static bool planificacion_pausada = false;
static int desalojos_pendientes = 0;

void pausar_planificacion(void)
{
    pthread_mutex_lock(&mutex_pausa);
    planificacion_pausada = true;
    pthread_mutex_unlock(&mutex_pausa);
}

void reanudar_planificacion(void)
{
    pthread_mutex_lock(&mutex_pausa);
    planificacion_pausada = false;
    pthread_cond_broadcast(&cond_pausa);
    pthread_mutex_unlock(&mutex_pausa);

    // Al reanudar puede haber quedado trabajo pendiente que nadie va a anunciar.
    notificar_planificador();
}

bool esta_pausado(void)
{
    pthread_mutex_lock(&mutex_pausa);
    bool pausado = planificacion_pausada;
    pthread_mutex_unlock(&mutex_pausa);
    return pausado;
}

void fijar_desalojos_pendientes(int cantidad)
{
    pthread_mutex_lock(&mutex_pausa);
    desalojos_pendientes = cantidad;
    pthread_cond_broadcast(&cond_pausa);
    pthread_mutex_unlock(&mutex_pausa);
}

void esperar_desalojos(void)
{
    pthread_mutex_lock(&mutex_pausa);
    while (desalojos_pendientes > 0)
        pthread_cond_wait(&cond_pausa, &mutex_pausa);
    pthread_mutex_unlock(&mutex_pausa);
}

void notificar_desalojo_completado(void)
{
    pthread_mutex_lock(&mutex_pausa);
    if (desalojos_pendientes > 0)
        desalojos_pendientes--;

    if (desalojos_pendientes == 0)
        pthread_cond_broadcast(&cond_pausa);

    pthread_mutex_unlock(&mutex_pausa);
}
