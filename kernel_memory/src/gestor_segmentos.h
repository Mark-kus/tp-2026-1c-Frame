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
 * @brief Inicializa la tabla de segmentos y el Mutex.
 *
 * Utiliza list_create() de la biblioteca commons [1, 2].
 *
 * @return t_list* Retorna un puntero a la nueva lista vacía.
 */
t_list *inicializar_tabla_segmentos();

/**
 * @brief Agrega un nuevo segmento a la tabla de forma segura (thread-safe).
 *
 * @param lista Puntero a la tabla de segmentos.
 * @param pid ID del proceso dueño del segmento.
 * @param id_segmento ID del segmento.
 * @param base Dirección base (dónde empieza).
 * @param tamanio Tamaño total del segmento.
 */
void agregar_segmento(t_list *lista, int pid, int id_segmento, int base, int tamanio);

/**
 * @brief Elimina de la tabla el segmento especificado por PID y Segment ID (thread-safe).
 *
 * @param lista Puntero a la tabla de segmentos.
 * @param pid ID del proceso.
 * @param id_segmento ID del segmento a borrar.
 */
void eliminar_segmento_por_ids(t_list *lista, int pid, int id_segmento);

/**
 * @brief Compacta la memoria administrativa y delega el corrimiento físico a una función externa (Stop-The-World).
 *
 * Ordena la tabla de segmentos por base. Itera los segmentos y, si detecta un hueco,
 * actualiza la base administrativa y llama a la función de corrimiento proporcionada por parámetro.
 *
 * @param lista_segmentos Puntero a la tabla de segmentos.
 * @param tabla_de_sticks Puntero a la lista de sticks.
 * @param funcion_corrimiento Puntero a la función que realizará el movimiento de memoria y envío de mensajes.
 */
void compactar_memoria(t_list *lista_segmentos, t_list *tabla_de_sticks, void (*funcion_corrimiento)(t_list *tabla_de_sticks, int base_vieja, int base_nueva, int tamanio));

/**
 * @brief Busca la mejor base disponible para un nuevo segmento usando Best-Fit o Worst-Fit (thread-safe).
 *
 * Itera la tabla de segmentos buscando huecos (espacios libres) entre ellos.
 * Para BEST: elige el hueco de menor tamaño que sea >= tamanio_requerido.
 * Para WORST: elige el hueco de mayor tamaño que sea >= tamanio_requerido.
 *
 * @param lista Puntero a la tabla de segmentos.
 * @param tamanio_requerido Tamaño del segmento que se desea ubicar.
 * @param tamanio_memoria Tamaño total de la memoria (límite máximo).
 * @param algoritmo Estrategia a utilizar (BEST o WORST).
 * @return int Retorna la base encontrada para el segmento, o -1 si no hay espacio.
 */
int buscar_base_libre(t_list *lista, int tamanio_requerido, int tamanio_memoria, t_algoritmo algoritmo);

/**
 * @brief Busca todos los segmentos asignados a un PID y los agrega a la lista destino (thread-safe).
 *
 * Utiliza list_filter() para obtener los coincidentes y list_add_all() para anexarlos
 * a la lista proporcionada por parámetro.
 *
 * @param tabla_segmentos Puntero a la tabla principal de segmentos.
 * @param pid ID del proceso dueño de los segmentos que queremos buscar.
 * @param lista_destino Lista (ya inicializada) a la que se le asignarán/agregarán los segmentos encontrados.
 */
void obtener_segmentos_por_pid(t_list *tabla_segmentos, int pid, t_list *lista_destino);

/**
 * @brief Busca (sin eliminar) el segmento de un PID con un ID de segmento
 * determinado (thread-safe). Se usa para traducir una dirección lógica
 * [id_segmento | desplazamiento] a la base física del segmento.
 *
 * @param lista Puntero a la tabla de segmentos.
 * @param pid ID del proceso dueño del segmento.
 * @param id_segmento ID del segmento buscado.
 * @return t_segmento* Puntero al segmento encontrado, o NULL si no existe.
 */
t_segmento *buscar_segmento_por_ids(t_list *lista, int pid, int id_segmento);

#endif