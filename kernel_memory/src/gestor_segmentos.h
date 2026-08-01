#ifndef GESTOR_SEGMENTOS_H_
#define GESTOR_SEGMENTOS_H_

#include <stdlib.h>
#include <stdbool.h>
#include <pthread.h>
#include <commons/collections/list.h>
#include "structs.h"

// --- ESTRUCTURA ---
typedef enum
{
    BEST,
    WORST
} t_algoritmo;

// --- VARIABLES GLOBALES PARA LOS CLOSURES ---
extern int pid_a_borrar;
extern int id_segmento_a_borrar;
extern int pid_a_filtrar;

// Mutex global para proteger la tabla de segmentos
extern pthread_mutex_t mutex_tabla_segmentos;

/**
 * Descripcion: Inicializa el mutex que protege la tabla de segmentos y crea la lista vacía que la representa.
 * @return Puntero a la nueva lista (t_list*) vacía de segmentos.
 */
t_list *inicializar_tabla_segmentos();

/**
 * Descripcion: Crea un nuevo segmento con los datos indicados y lo agrega al final de la tabla, de forma thread-safe.
 * @param lista Puntero a la tabla de segmentos.
 * @param pid ID del proceso dueño del segmento.
 * @param id_segmento ID del segmento.
 * @param base Dirección base física (dónde empieza) del segmento.
 * @param tamanio Tamaño total del segmento.
 * @return No retorna valor (void).
 */
void agregar_segmento(t_list *lista, int pid, int id_segmento, int base, int tamanio);

/**
 * Descripcion: Busca en la tabla el segmento cuyo PID e ID de segmento coinciden con los indicados, lo elimina y libera su memoria (thread-safe).
 * @param lista Puntero a la tabla de segmentos.
 * @param pid ID del proceso dueño del segmento.
 * @param id_segmento ID del segmento a borrar.
 * @return No retorna valor (void).
 */
void eliminar_segmento_por_ids(t_list *lista, int pid, int id_segmento);

/**
 * Descripcion: Compacta administrativamente la tabla de segmentos (Stop-The-World). Ordena
 * los segmentos por base, y por cada uno que tenga un hueco antes le reasigna la base
 * contigua a la del segmento previo e invoca la función de corrimiento recibida para que
 * mueva físicamente los datos en los sticks a la nueva base.
 * @param lista_segmentos Puntero a la tabla de segmentos.
 * @param tabla_de_sticks Puntero a la lista de sticks, que se reenvía sin modificar a funcion_corrimiento.
 * @param funcion_corrimiento Puntero a la función que realiza el movimiento físico de memoria (recibe la tabla de sticks, la base vieja, la base nueva y el tamaño a mover).
 * @return No retorna valor (void).
 */
void compactar_memoria(t_list *lista_segmentos, t_list *tabla_de_sticks, void (*funcion_corrimiento)(t_list *tabla_de_sticks, int base_vieja, int base_nueva, int tamanio));

/**
 * Descripcion: Busca la mejor base disponible para un nuevo segmento recorriendo los huecos
 * entre segmentos ordenados por base. Con BEST elige el hueco de menor tamaño que alcance;
 * con WORST elige el hueco de mayor tamaño que alcance (thread-safe).
 * @param lista Puntero a la tabla de segmentos.
 * @param tamanio_requerido Tamaño del segmento que se desea ubicar.
 * @param tamanio_memoria Tamaño total de la memoria (límite máximo).
 * @param algoritmo Estrategia a utilizar (BEST o WORST).
 * @return La base encontrada para el segmento, o -1 si no hay ningún hueco que alcance.
 */
int buscar_base_libre(t_list *lista, int tamanio_requerido, int tamanio_memoria, t_algoritmo algoritmo);

/**
 * Descripcion: Filtra de la tabla principal todos los segmentos que pertenecen a un PID y los agrega (por referencia) a la lista destino, de forma thread-safe.
 * @param tabla_segmentos Puntero a la tabla principal de segmentos.
 * @param pid ID del proceso dueño de los segmentos que se buscan.
 * @param lista_destino Lista (ya inicializada) a la que se le agregan los segmentos encontrados.
 * @return No retorna valor (void).
 */
void obtener_segmentos_por_pid(t_list *tabla_segmentos, int pid, t_list *lista_destino);

/**
 * Descripcion: Busca (sin eliminar) el segmento de un PID con un ID de segmento determinado
 * (thread-safe). Se usa para traducir una dirección lógica [id_segmento | desplazamiento] a
 * la base física del segmento.
 * @param lista Puntero a la tabla de segmentos.
 * @param pid ID del proceso dueño del segmento.
 * @param id_segmento ID del segmento buscado.
 * @return Puntero al segmento encontrado, o NULL si no existe.
 */
t_segmento *buscar_segmento_por_ids(t_list *lista, int pid, int id_segmento);

#endif