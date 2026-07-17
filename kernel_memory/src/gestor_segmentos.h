#ifndef GESTOR_SEGMENTOS_H_
#define GESTOR_SEGMENTOS_H_

#include <stdlib.h>
#include <stdbool.h>
#include <pthread.h>
#include <commons/collections/list.h>

// --- ESTRUCTURA ---
typedef struct
{
    int pid;
    int id_segmento;
    int base;
    int tamanio;
} t_segmento;

// --- VARIABLES GLOBALES PARA LOS CLOSURES ---
int pid_a_borrar;
int id_segmento_a_borrar;

// Mutex global para proteger la tabla de segmentos
pthread_mutex_t mutex_tabla_segmentos;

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
 * @brief Compacta la memoria moviendo los segmentos para que queden contiguos al inicio (thread-safe).
 *
 * Primero ordena la tabla según la base actual usando list_sort() [3, 4].
 * Luego itera calculando la nueva base para simular que todos los bloques libres
 * del medio desaparecieron y los segmentos quedaron pegados.
 *
 * @param lista Puntero a la tabla de segmentos.
 */
void compactar_memoria(t_list *lista);

#endif