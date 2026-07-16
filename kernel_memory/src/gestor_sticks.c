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

// --- 1. AGREGAR stickS ---
void agregar_stick(t_list *lista, char *ip, int puerto, int tamanio, int fd)
{
    int nueva_base = 0;

    // Bloqueamos DESDE el cálculo de la base hasta la inserción final
    pthread_mutex_lock(&mutex_lista);

    // Si la lista no está vacía, calculamos la base a partir del último stick
    if (!list_is_empty(lista))
    {
        // Obtenemos la cantidad de sticks para saber el índice del último
        int indice_ultimo = list_size(lista) - 1;

        // Obtenemos el último stick
        t_stick *ultimo_stick = (t_stick *)list_get(lista, indice_ultimo);

        // La nueva base es donde termina el stick anterior
        nueva_base = ultimo_stick->base_global + ultimo_stick->tamanio;
    }

    // Reservamos y asignamos los datos
    t_stick *nuevo_stick = malloc(sizeof(t_stick));
    nuevo_stick->ip = string_duplicate(ip);
    nuevo_stick->puerto = puerto;
    nuevo_stick->base_global = nueva_base;
    nuevo_stick->tamanio = tamanio;
    nuevo_stick->fd = fd;

    // Agregamos el stick al final de la lista
    list_add(lista, nuevo_stick);

    // Liberamos el mutex una vez que el stick ya está seguro en la lista
    pthread_mutex_unlock(&mutex_lista);
}

// --- 2. ELIMINAR UN stick ESPECÍFICO ---

/**
 * @brief Función auxiliar (closure) utilizada internamente para buscar un stick por su puerto.
 *
 * Compara el puerto del stick iterado con la variable global 'puerto_a_borrar'.
 *
 * @param ptr Puntero genérico al stick actual de la iteración.
 * @return true Si el puerto coincide.
 * @return false Si el puerto no coincide.
 */
static bool _es_el_stick_a_borrar(void *ptr)
{
    t_stick *stick = (t_stick *)ptr;
    return stick->puerto == puerto_a_borrar;
}

/**
 * @brief Función destructora encargada de liberar la memoria de un stick.
 *
 * Libera primero la memoria de la cadena IP reservada dinámicamente y luego
 * la memoria de la propia estructura t_stick.
 *
 * @param ptr Puntero genérico al stick que se desea destruir.
 */
static void destruir_stick(void *ptr)
{
    t_stick *stick = (t_stick *)ptr;
    free(stick->ip);
    free(stick);
}

void eliminar_stick_por_puerto(t_list *lista, int puerto)
{
    // Bloqueamos DESDE el momento en que asignamos la variable global
    pthread_mutex_lock(&mutex_lista);

    puerto_a_borrar = puerto;
    list_remove_and_destroy_by_condition(lista, _es_el_stick_a_borrar, destruir_stick);

    // Desbloqueamos una vez que la eliminación y el uso del closure terminaron
    pthread_mutex_unlock(&mutex_lista);
}

// --- 3. BUSCAR UN stick POR RANGO ---

/**
 * @brief Función auxiliar (closure) utilizada internamente para buscar por rango.
 *
 * Verifica si la variable global 'numero_a_buscar' se encuentra dentro del rango
 * definido por 'base_global' hasta 'base_global + tamanio'.
 *
 * @param ptr Puntero genérico al stick actual de la iteración.
 * @return true Si el número se encuentra dentro del rango del stick.
 * @return false Si el número no pertenece a este rango.
 */
bool _rango_acepta_numero(void *ptr)
{
    t_stick *stick = (t_stick *)ptr;
    int limite_superior = stick->base_global + stick->tamanio;

    return (numero_a_buscar >= stick->base_global) && (numero_a_buscar < limite_superior);
}

t_stick *buscar_stick_por_rango(t_list *lista, int numero)
{
    // Bloqueamos DESDE el momento en que asignamos la variable global
    pthread_mutex_lock(&mutex_lista);

    numero_a_buscar = numero;
    t_stick *stick_encontrado = (t_stick *)list_find(lista, _rango_acepta_numero);

    // Desbloqueamos recién cuando terminamos de iterar la lista
    pthread_mutex_unlock(&mutex_lista);

    return stick_encontrado;
}

// --- 4. DESTRUIR LA LISTA ---
void destruir_lista(t_list *lista)
{
    // Bloqueamos durante la destrucción por si hay hilos rezagados intentando acceder
    pthread_mutex_lock(&mutex_lista);
    list_destroy_and_destroy_elements(lista, destruir_stick);
    pthread_mutex_unlock(&mutex_lista);

    // Destruimos el mutex ya que la lista dejó de existir
    pthread_mutex_destroy(&mutex_lista);
}

// --- 5. INFORMAR MEMORIA TOTAL ---
void calcular_memoria_total(t_list *lista, uint32_t *memoria_total)
{
    *memoria_total = 0;

    void sumar_memoria(void *ptr)
    {
        t_stick *stick_actual = (t_stick *)ptr;
        *memoria_total += stick_actual->tamanio;
    }

    pthread_mutex_lock(&mutex_lista);
    list_iterate(lista, sumar_memoria);
    pthread_mutex_unlock(&mutex_lista);
}