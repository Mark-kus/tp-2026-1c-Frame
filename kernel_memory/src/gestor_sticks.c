#include "gestor_sticks.h"

// --- VARIABLES GLOBALES PARA LOS CLOSURES ---
int puerto_a_borrar;
int numero_a_buscar;

pthread_mutex_t mutex_lista;

// --- 0. INICIALIZAR LA LISTA ---
t_list *inicializar_lista()
{
    pthread_mutex_init(&mutex_lista, NULL);
    return list_create();
}

// --- 1. AGREGAR ELEMENTOS ---
void agregar_elemento(t_list *lista, char *ip, int puerto, int tamanio, int fd)
{
    int nueva_base = 0;

    // Bloqueamos DESDE el cálculo de la base hasta la inserción final
    pthread_mutex_lock(&mutex_lista);

    // Si la lista no está vacía, calculamos la base a partir del último elemento
    if (!list_is_empty(lista))
    {
        // Obtenemos la cantidad de elementos para saber el índice del último
        int indice_ultimo = list_size(lista) - 1;

        // Obtenemos el último elemento
        t_elemento *ultimo_elemento = (t_elemento *)list_get(lista, indice_ultimo);

        // La nueva base es donde termina el elemento anterior
        nueva_base = ultimo_elemento->base_global + ultimo_elemento->tamanio;
    }

    // Reservamos y asignamos los datos
    t_elemento *nuevo_elemento = malloc(sizeof(t_elemento));
    nuevo_elemento->ip = string_duplicate(ip);
    nuevo_elemento->puerto = puerto;
    nuevo_elemento->base_global = nueva_base;
    nuevo_elemento->tamanio = tamanio;
    nuevo_elemento->fd = fd;

    // Agregamos el elemento al final de la lista
    list_add(lista, nuevo_elemento);

    // Liberamos el mutex una vez que el elemento ya está seguro en la lista
    pthread_mutex_unlock(&mutex_lista);
}

// --- 2. ELIMINAR UN ELEMENTO ESPECÍFICO ---

/**
 * @brief Función auxiliar (closure) utilizada internamente para buscar un elemento por su puerto.
 *
 * Compara el puerto del elemento iterado con la variable global 'puerto_a_borrar'.
 *
 * @param ptr Puntero genérico al elemento actual de la iteración.
 * @return true Si el puerto coincide.
 * @return false Si el puerto no coincide.
 */
static bool _es_el_elemento_a_borrar(void *ptr)
{
    t_elemento *elemento = (t_elemento *)ptr;
    return elemento->puerto == puerto_a_borrar;
}

/**
 * @brief Función destructora encargada de liberar la memoria de un elemento.
 *
 * Libera primero la memoria de la cadena IP reservada dinámicamente y luego
 * la memoria de la propia estructura t_elemento.
 *
 * @param ptr Puntero genérico al elemento que se desea destruir.
 */
static void destruir_elemento(void *ptr)
{
    t_elemento *elemento = (t_elemento *)ptr;
    free(elemento->ip);
    free(elemento);
}

void eliminar_elemento_por_puerto(t_list *lista, int puerto)
{
    // Bloqueamos DESDE el momento en que asignamos la variable global
    pthread_mutex_lock(&mutex_lista);

    puerto_a_borrar = puerto;
    list_remove_and_destroy_by_condition(lista, _es_el_elemento_a_borrar, destruir_elemento);

    // Desbloqueamos una vez que la eliminación y el uso del closure terminaron
    pthread_mutex_unlock(&mutex_lista);
}

// --- 3. BUSCAR UN ELEMENTO POR RANGO ---

/**
 * @brief Función auxiliar (closure) utilizada internamente para buscar por rango.
 *
 * Verifica si la variable global 'numero_a_buscar' se encuentra dentro del rango
 * definido por 'base_global' hasta 'base_global + tamanio'.
 *
 * @param ptr Puntero genérico al elemento actual de la iteración.
 * @return true Si el número se encuentra dentro del rango del elemento.
 * @return false Si el número no pertenece a este rango.
 */
bool _rango_acepta_numero(void *ptr)
{
    t_elemento *elemento = (t_elemento *)ptr;
    int limite_superior = elemento->base_global + elemento->tamanio;

    return (numero_a_buscar >= elemento->base_global) && (numero_a_buscar < limite_superior);
}

t_elemento *buscar_elemento_por_rango(t_list *lista, int numero)
{
    // Bloqueamos DESDE el momento en que asignamos la variable global
    pthread_mutex_lock(&mutex_lista);

    numero_a_buscar = numero;
    t_elemento *elemento_encontrado = (t_elemento *)list_find(lista, _rango_acepta_numero);

    // Desbloqueamos recién cuando terminamos de iterar la lista
    pthread_mutex_unlock(&mutex_lista);

    return elemento_encontrado;
}

// --- 4. DESTRUIR LA LISTA ---
void destruir_lista(t_list *lista)
{
    // Bloqueamos durante la destrucción por si hay hilos rezagados intentando acceder
    pthread_mutex_lock(&mutex_lista);
    list_destroy_and_destroy_elements(lista, destruir_elemento);
    pthread_mutex_unlock(&mutex_lista);

    // Destruimos el mutex ya que la lista dejó de existir
    pthread_mutex_destroy(&mutex_lista);
}