#include "gestor_swap_bitmap.h"
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *bitmap = NULL; 
static uint32_t cant_bloques_total = 0;
static pthread_mutex_t mutex_bitmap = PTHREAD_MUTEX_INITIALIZER;

void gestor_swap_bitmap_init(uint32_t cant_bloques)
{
    pthread_mutex_lock(&mutex_bitmap);

    if (bitmap != NULL)
        free(bitmap);

    cant_bloques_total = cant_bloques;
    bitmap = malloc(cant_bloques_total);
    if (bitmap != NULL)
        memset(bitmap, 0, cant_bloques_total);

    pthread_mutex_unlock(&mutex_bitmap);

    log_info(logger, "Bitmap de bloques de swap inicializado (%u bloques)", cant_bloques);
}

int32_t gestor_swap_bitmap_asignar(void)
{
    int32_t resultado = -1;

    pthread_mutex_lock(&mutex_bitmap);

    if (bitmap != NULL)
    {
        for (uint32_t i = 0; i < cant_bloques_total; i++)
        {
            if (bitmap[i] == 0)
            {
                bitmap[i] = 1;
                resultado = (int32_t)i;
                break;
            }
        }
    }

    pthread_mutex_unlock(&mutex_bitmap);

    if (resultado == -1)
        log_error(logger, "No hay bloques de swap libres");

    return resultado;
}

void gestor_swap_bitmap_liberar(uint32_t nro_bloque)
{
    pthread_mutex_lock(&mutex_bitmap);

    if (bitmap != NULL && nro_bloque < cant_bloques_total)
        bitmap[nro_bloque] = 0;

    pthread_mutex_unlock(&mutex_bitmap);
}

uint32_t gestor_swap_bitmap_libres(void)
{
    uint32_t libres = 0;

    pthread_mutex_lock(&mutex_bitmap);

    if (bitmap != NULL)
        for (uint32_t i = 0; i < cant_bloques_total; i++)
            if (bitmap[i] == 0)
                libres++;

    pthread_mutex_unlock(&mutex_bitmap);

    return libres;
}

void gestor_swap_bitmap_destroy(void)
{
    pthread_mutex_lock(&mutex_bitmap);
    free(bitmap);
    bitmap = NULL;
    cant_bloques_total = 0;
    pthread_mutex_unlock(&mutex_bitmap);
}
