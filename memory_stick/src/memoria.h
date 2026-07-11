#ifndef MEMORIA_STICK_H_
#define MEMORIA_STICK_H_

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <commons/log.h>

extern t_log *logger;

typedef struct
{
    void *base;
    uint32_t size_bytes;
    uint32_t memory_delay_ms;
    pthread_mutex_t mutex;
} t_memoria_stick;

t_memoria_stick *memoria_stick_crear(uint32_t size_bytes, uint32_t memory_delay_ms);
void memoria_stick_destruir(t_memoria_stick *memoria);
int memoria_stick_escribir(t_memoria_stick *memoria, uint32_t direccion_fisica, uint32_t cantidad_bytes, const void *datos);
int memoria_stick_leer(t_memoria_stick *memoria, uint32_t direccion_fisica, uint32_t cantidad_bytes, void **datos_leidos);

#endif
