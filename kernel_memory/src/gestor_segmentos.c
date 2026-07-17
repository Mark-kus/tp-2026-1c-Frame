#include "gestor_segmentos.h"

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
t_list *inicializar_tabla_segmentos()
{
    pthread_mutex_init(&mutex_tabla_segmentos, NULL);
    return list_create();
}

/**
 * @brief Agrega un nuevo segmento a la tabla de forma segura (thread-safe).
 *
 * @param lista Puntero a la tabla de segmentos.
 * @param pid ID del proceso dueño del segmento.
 * @param id_segmento ID del segmento.
 * @param base Dirección base (dónde empieza).
 * @param tamanio Tamaño total del segmento.
 */
void agregar_segmento(t_list *lista, int pid, int id_segmento, int base, int tamanio)
{
    t_segmento *nuevo_segmento = malloc(sizeof(t_segmento));
    nuevo_segmento->pid = pid;
    nuevo_segmento->id_segmento = id_segmento;
    nuevo_segmento->base = base;
    nuevo_segmento->tamanio = tamanio;

    pthread_mutex_lock(&mutex_tabla_segmentos);
    list_add(lista, nuevo_segmento); // Agrega al final de la lista [1, 7]
    pthread_mutex_unlock(&mutex_tabla_segmentos);
}

/**
 * @brief Closure para encontrar un segmento por su PID y su ID de segmento.
 */
static bool _es_el_segmento_a_borrar(void *ptr)
{
    t_segmento *segmento = (t_segmento *)ptr;
    return (segmento->pid == pid_a_borrar) && (segmento->id_segmento == id_segmento_a_borrar);
}

/**
 * @brief Destructor de memoria para un nodo de segmento.
 */
static void destruir_segmento(void *ptr)
{
    // Como los campos son tipos primitivos (int), con un solo free alcanza.
    free(ptr);
}

/**
 * @brief Elimina de la tabla el segmento especificado por PID y Segment ID (thread-safe).
 *
 * @param lista Puntero a la tabla de segmentos.
 * @param pid ID del proceso.
 * @param id_segmento ID del segmento a borrar.
 */
void eliminar_segmento_por_ids(t_list *lista, int pid, int id_segmento)
{
    pthread_mutex_lock(&mutex_tabla_segmentos);

    // Seteamos las variables globales para el closure
    pid_a_borrar = pid;
    id_segmento_a_borrar = id_segmento;

    // Remueve y libera el primer elemento que cumpla con la doble condición [8, 9]
    list_remove_and_destroy_by_condition(lista, _es_el_segmento_a_borrar, destruir_segmento);

    pthread_mutex_unlock(&mutex_tabla_segmentos);
}

/**
 * @brief Closure auxiliar para ordenar los segmentos de menor a mayor base.
 */
static bool _menor_base(void *a, void *b)
{
    t_segmento *seg_a = (t_segmento *)a;
    t_segmento *seg_b = (t_segmento *)b;
    return seg_a->base <= seg_b->base;
}

/**
 * @brief Compacta la memoria moviendo los segmentos para que queden contiguos al inicio (thread-safe).
 *
 * Primero ordena la tabla según la base actual usando list_sort() [3, 4].
 * Luego itera calculando la nueva base para simular que todos los bloques libres
 * del medio desaparecieron y los segmentos quedaron pegados.
 *
 * @param lista Puntero a la tabla de segmentos.
 */
void compactar_memoria(t_list *lista)
{
    pthread_mutex_lock(&mutex_tabla_segmentos);

    // 1. Ordenamos la lista por su base actual para mantener el orden físico relativo
    list_sort(lista, _menor_base);

    int base_actual_compactada = 0;

    // 2. Obtenemos el tamaño de la lista para iterar [3, 5]
    int cantidad_segmentos = list_size(lista);

    // 3. Iteramos y actualizamos las bases de cada segmento
    for (int i = 0; i < cantidad_segmentos; i++)
    {
        t_segmento *segmento = (t_segmento *)list_get(lista, i); // [6, 10]

        // Actualizamos la base lógica del segmento en la tabla
        segmento->base = base_actual_compactada;

        // La próxima base disponible es donde termina el segmento actual
        base_actual_compactada += segmento->tamanio;
    }

    pthread_mutex_unlock(&mutex_tabla_segmentos);
}
