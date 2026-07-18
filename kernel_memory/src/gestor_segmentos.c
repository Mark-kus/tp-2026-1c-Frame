#include "gestor_segmentos.h"

// --- VARIABLES GLOBALES PARA LOS CLOSURES ---

int pid_a_borrar;
int id_segmento_a_borrar;

// Mutex global para proteger la tabla de segmentos
pthread_mutex_t mutex_tabla_segmentos;

t_list *inicializar_tabla_segmentos()
{
    pthread_mutex_init(&mutex_tabla_segmentos, NULL);
    return list_create();
}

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
 * @brief Compacta la memoria administrativa y delega el corrimiento físico a una función externa (Stop-The-World).
 * 
 * Ordena la tabla de segmentos por base. Itera los segmentos y, si detecta un hueco, 
 * actualiza la base administrativa y llama a la función de corrimiento proporcionada por parámetro.
 * 
 * @param lista_segmentos Puntero a la tabla de segmentos.
 * @param tabla_de_sticks Puntero a la lista de sticks.
 * @param funcion_corrimiento Puntero a la función que realizará el movimiento de memoria y envío de mensajes.
 */
void compactar_memoria(t_list* lista_segmentos, t_list* tabla_de_sticks, void (*funcion_corrimiento)(t_list* tabla_de_sticks, int base_vieja, int base_nueva, int tamanio)) {
    
    pthread_mutex_lock(&mutex_tabla_segmentos);

    // 1. Ordenamos lógicamente la lista por su base actual de menor a mayor
    list_sort(lista_segmentos, _menor_base); 

    int base_actual_compactada = 0;
    int cantidad_segmentos = list_size(lista_segmentos); 

    // 2. Iteramos y procesamos cada segmento
    for(int i = 0; i < cantidad_segmentos; i++) {
        t_segmento* segmento = (t_segmento*) list_get(lista_segmentos, i); 
        
        // Verificamos si el segmento necesita ser movido (si hay un hueco antes que él)
        if (segmento->base != base_actual_compactada) {
            
            int base_vieja = segmento->base;
            
            // A) Actualizar la base en nuestra tabla administrativa
            segmento->base = base_actual_compactada;
            
            // B) Llamar a la función externa delegando la responsabilidad física y de red
            funcion_corrimiento(tabla_de_sticks, base_vieja, base_actual_compactada, segmento->tamanio);
        }
        
        // Calculamos la próxima base disponible
        base_actual_compactada += segmento->tamanio;
    }

    pthread_mutex_unlock(&mutex_tabla_segmentos);
}

int buscar_base_libre(t_list* lista, int tamanio_requerido, int tamanio_memoria, t_algoritmo algoritmo) {
    int mejor_base = -1;
    
    // Para BEST, buscamos el mínimo, inicializamos con un valor inalcanzable (tamanio_memoria + 1)
    // Para WORST, buscamos el máximo, inicializamos en -1
    int tamanio_mejor_hueco = (algoritmo == BEST) ? (tamanio_memoria + 1) : -1;

    pthread_mutex_lock(&mutex_tabla_segmentos);

    // 1. Es vital ordenar la lista por base antes de buscar huecos [1, 4]
    // (Utiliza el closure '_menor_base' que ya definimos en el código anterior)
    list_sort(lista, _menor_base);

    int base_libre_actual = 0;
    int cantidad_segmentos = list_size(lista); // [2]

    // 2. Buscamos huecos ENTRE los segmentos existentes
    for (int i = 0; i < cantidad_segmentos; i++) {
        t_segmento* segmento = (t_segmento*) list_get(lista, i); // [3]

        // El tamaño del hueco es la distancia entre donde terminó el anterior y donde empieza este
        int hueco_tamanio = segmento->base - base_libre_actual;

        // Evaluamos si el hueco nos sirve
        if (hueco_tamanio >= tamanio_requerido) {
            if (algoritmo == BEST && hueco_tamanio < tamanio_mejor_hueco) {
                mejor_base = base_libre_actual;
                tamanio_mejor_hueco = hueco_tamanio;
            } else if (algoritmo == WORST && hueco_tamanio > tamanio_mejor_hueco) {
                mejor_base = base_libre_actual;
                tamanio_mejor_hueco = hueco_tamanio;
            }
        }

        // Avanzamos nuestra "base_libre_actual" hasta el final del segmento que acabamos de leer
        base_libre_actual = segmento->base + segmento->tamanio;
    }

    // 3. Chequeamos el último hueco (desde que terminó el último segmento hasta el fin de la memoria)
    int hueco_final_tamanio = tamanio_memoria - base_libre_actual;
    
    if (hueco_final_tamanio >= tamanio_requerido) {
        if (algoritmo == BEST && hueco_final_tamanio < tamanio_mejor_hueco) {
            mejor_base = base_libre_actual;
        } else if (algoritmo == WORST && hueco_final_tamanio > tamanio_mejor_hueco) {
            mejor_base = base_libre_actual;
        }
    }

    pthread_mutex_unlock(&mutex_tabla_segmentos);

    return mejor_base;
}