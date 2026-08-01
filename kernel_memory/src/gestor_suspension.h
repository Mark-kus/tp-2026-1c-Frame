#ifndef GESTOR_SUSPENSION_H_
#define GESTOR_SUSPENSION_H_

#include <stdint.h>
#include <stdbool.h>
#include <commons/log.h>
#include <commons/collections/list.h>
#include <commons/collections/dictionary.h>

extern t_log *logger;

/**
 * Descripcion: Suspensión de procesos: mueve los segmentos de un proceso de los sticks a
 * swap y los trae de vuelta. Inicializa (si no existe) el diccionario de segmentos
 * suspendidos por PID y resetea el contador del bump allocator de bloques de swap
 * (asignación sin reuso: cada suspensión consume bloques nuevos y los viejos no se reciclan).
 * @return No retorna valor (void).
 */
void gestor_suspension_init(void);

/**
 * Descripcion: Baja a swap todos los segmentos del proceso (leyendo su contenido de los
 * sticks y escribiéndolo en bloques nuevos de swap) y los libera de los sticks, guardando el
 * mapeo de segmentos suspendidos para poder des-suspenderlo después. Si algún segmento falla
 * al bajar, no se libera nada y la operación se aborta.
 * @param pid Proceso a suspender.
 * @param bytes_liberados Salida: cuántos bytes se liberaron de memoria principal.
 * @return 0 si se pudo suspender, -1 si no.
 */
int suspender_proceso(uint32_t pid, uint32_t *bytes_liberados);

/**
 * Descripcion: Trae de vuelta a memoria principal los segmentos de un proceso suspendido.
 * Va en dos pasadas: primero reserva lugar para TODOS los segmentos (sin compactar) y recién
 * si entraron todos copia los datos desde swap a los sticks. Si alguno no entra, deshace las
 * reservas y falla: dejar un proceso a medio traer es peor que no traerlo.
 * @param pid Proceso a des-suspender.
 * @return 0 si entró completo, -1 si no había lugar o el PID no estaba suspendido.
 */
int desuspender_proceso(uint32_t pid);

/**
 * Descripcion: Simula, sobre una copia de la tabla de segmentos, si el proceso suspendido
 * entraría en memoria SIN compactar, sin modificar el estado real de la memoria.
 * @param pid Proceso suspendido a evaluar.
 * @param bytes_requeridos Salida: cuánto ocupa en total el proceso suspendido.
 * @return true si entra tal como está la memoria ahora (o si no tenía segmentos suspendidos), false si no entra o si el PID no está suspendido.
 */
bool proceso_entra_sin_compactar(uint32_t pid, uint32_t *bytes_requeridos);

/**
 * Descripcion: Indica si el proceso tiene segmentos guardados en swap (está suspendido).
 * @param pid Proceso a consultar.
 * @return true si el proceso tiene segmentos en swap, false en caso contrario.
 */
bool proceso_esta_suspendido(uint32_t pid);

/**
 * Descripcion: Destruye por completo el diccionario de segmentos suspendidos por PID, liberando todas las entradas guardadas.
 * @return No retorna valor (void).
 */
void gestor_suspension_destroy(void);

#endif
