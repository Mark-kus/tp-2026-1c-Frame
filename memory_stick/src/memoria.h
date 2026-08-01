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

/**
 * Descripcion: Reserva e inicializa una memoria simulada de stick: aloca la estructura y el buffer de
 * bytes (inicializado en cero), guarda el tamaño y el delay configurado, e inicializa el mutex que protege
 * los accesos concurrentes.
 * @param size_bytes Tamaño en bytes del buffer de memoria a reservar.
 * @param memory_delay_ms Retardo en milisegundos que se simulará en cada operacion de lectura/escritura.
 * @return Puntero a la nueva t_memoria_stick reservada, o NULL si falló la reserva de memoria o la inicializacion del mutex.
 */
t_memoria_stick *memoria_stick_crear(uint32_t size_bytes, uint32_t memory_delay_ms);

/**
 * Descripcion: Libera todos los recursos asociados a una memoria stick: destruye el mutex y libera el
 * buffer de datos y la estructura misma. Si el puntero recibido es NULL, no hace nada.
 * @param memoria Memoria stick a destruir.
 * @return No retorna valor (void).
 */
void memoria_stick_destruir(t_memoria_stick *memoria);

/**
 * Descripcion: Escribe una cantidad de bytes en una direccion fisica de la memoria simulada, validando
 * que la solicitud sea correcta y que el rango caiga dentro de la capacidad del stick. Simula el delay de
 * memoria configurado y protege la copia de datos con el mutex de la memoria.
 * @param memoria Memoria stick sobre la que se escribe.
 * @param direccion_fisica Direccion (offset) dentro del buffer de memoria donde comienza la escritura.
 * @param cantidad_bytes Cantidad de bytes a escribir.
 * @param datos Buffer de origen con los datos a copiar hacia la memoria.
 * @return 0 si la escritura se realizo correctamente, -1 si la solicitud es invalida, el rango esta fuera de la capacidad o no se pudo tomar el mutex.
 */
int memoria_stick_escribir(t_memoria_stick *memoria, uint32_t direccion_fisica, uint32_t cantidad_bytes, const void *datos);

/**
 * Descripcion: Lee una cantidad de bytes desde una direccion fisica de la memoria simulada, validando la
 * solicitud y el rango, reservando un buffer nuevo con la copia de los datos leidos. Simula el delay de
 * memoria configurado y protege el acceso con el mutex de la memoria.
 * @param memoria Memoria stick desde la que se lee.
 * @param direccion_fisica Direccion (offset) dentro del buffer de memoria donde comienza la lectura.
 * @param cantidad_bytes Cantidad de bytes a leer.
 * @param datos_leidos Puntero de salida donde se guarda el buffer recién reservado con los datos leidos (el llamador es responsable de liberarlo).
 * @return 0 si la lectura se realizo correctamente, -1 si la solicitud es invalida, el rango esta fuera de la capacidad, no se pudo reservar el buffer o no se pudo tomar el mutex.
 */
int memoria_stick_leer(t_memoria_stick *memoria, uint32_t direccion_fisica, uint32_t cantidad_bytes, void **datos_leidos);

#endif
