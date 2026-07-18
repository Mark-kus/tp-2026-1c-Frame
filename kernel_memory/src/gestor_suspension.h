#ifndef GESTOR_SUSPENSION_H_
#define GESTOR_SUSPENSION_H_

#include <stdint.h>
#include <stdbool.h>
#include <commons/log.h>
#include <commons/collections/list.h>
#include <commons/collections/dictionary.h>

extern t_log *logger;

/**
 * Suspension de procesos: mueve los segmentos de un proceso de los sticks a swap y
 * los trae de vuelta.
 *
 * Sobre la asignacion de bloques de swap: se usa un bump allocator sin reuso, o sea
 * que cada suspension consume bloques nuevos y los viejos no se reciclan. Es una
 * simplificacion deliberada; alcanza para el TP y no cambia el protocolo. Si en algun
 * momento hace falta reusar, entra un bitmap sobre swap_size_total/swap_block_size
 * sin tocar nada de afuera.
 */
void gestor_suspension_init(void);

/**
 * Baja a swap todos los segmentos del proceso y los libera de los sticks.
 *
 * @param pid Proceso a suspender.
 * @param bytes_liberados Salida: cuantos bytes se liberaron de memoria principal.
 * @return 0 si se pudo suspender, -1 si no.
 */
int suspender_proceso(uint32_t pid, uint32_t *bytes_liberados);

/**
 * Trae de vuelta a memoria principal los segmentos de un proceso suspendido.
 *
 * Va en dos pasadas: primero reserva lugar para TODOS los segmentos (sin compactar) y
 * recien si entraron todos copia los datos desde swap. Si alguno no entra, deshace las
 * reservas y falla: dejar un proceso a medio traer es peor que no traerlo.
 *
 * @param pid Proceso a des-suspender.
 * @return 0 si entro completo, -1 si no habia lugar.
 */
int desuspender_proceso(uint32_t pid);

/**
 * Simula si el proceso entraria en memoria SIN compactar, sin tocar nada.
 *
 * @param pid Proceso suspendido a evaluar.
 * @param bytes_requeridos Salida: cuanto ocupa en total.
 * @return true si entra tal como esta la memoria ahora.
 */
bool proceso_entra_sin_compactar(uint32_t pid, uint32_t *bytes_requeridos);

/** true si el proceso tiene segmentos en swap. */
bool proceso_esta_suspendido(uint32_t pid);

void gestor_suspension_destroy(void);

#endif
