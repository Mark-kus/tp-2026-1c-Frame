#include "gestor_sticks.h"

// --- VARIABLES GLOBALES PARA LOS CLOSURES ---
int fd_a_borrar;
int numero_a_buscar;

pthread_mutex_t mutex_lista;

// --- 0. INICIALIZAR LA LISTA ---
t_list *inicializar_tabla_sticks()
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
 * @brief Función auxiliar (closure) utilizada internamente para buscar un stick por su fd.
 *
 * Compara el puerto del stick iterado con la variable global 'fd_a_borrar'.
 *
 * @param ptr Puntero genérico al stick actual de la iteración.
 * @return true Si el puerto coincide.
 * @return false Si el puerto no coincide.
 */
static bool _es_el_stick_a_borrar(void *ptr)
{
    t_stick *stick = (t_stick *)ptr;
    return stick->fd == fd_a_borrar;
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

void eliminar_stick_por_fd(t_list *lista, int fd)
{
    // Bloqueamos DESDE el momento en que asignamos la variable global
    pthread_mutex_lock(&mutex_lista);

    fd_a_borrar = fd;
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

void obtener_sticks_y_tamanios(t_list *lista, uint32_t *out_cantidad, uint32_t **out_sizes)
{
    pthread_mutex_lock(&mutex_lista);

    uint32_t cantidad = (uint32_t)list_size(lista);
    uint32_t *sizes = NULL;

    if (cantidad > 0)
    {
        sizes = malloc(cantidad * sizeof(uint32_t));
        if (sizes != NULL)
        {
            for (uint32_t i = 0; i < cantidad; i++)
            {
                t_stick *stick_actual = (t_stick *)list_get(lista, i);
                sizes[i] = (uint32_t)stick_actual->tamanio;
            }
        }
        else
        {
            cantidad = 0;
        }
    }

    pthread_mutex_unlock(&mutex_lista);

    if (out_cantidad != NULL)
        *out_cantidad = cantidad;
    if (out_sizes != NULL)
        *out_sizes = sizes;
}

/**
 * @brief Se encarga de mapear las direcciones globales a los sticks correspondientes
 * y fragmentar el movimiento si el segmento se cruza de sticks.
 *
 * @param tabla_de_sticks Puntero a la lista de sticks.
 * @param base_vieja Base original global.
 * @param base_nueva Nueva base global.
 * @param tamanio Tamaño total del segmento a mover.
 */
void mover_segmento_en_stick(t_list *tabla_de_sticks, int base_vieja, int base_nueva, int tamanio)
{
    int bytes_movidos = 0;

    // Iteramos hasta que la cantidad de bytes movidos sea igual al tamaño del segmento
    while (bytes_movidos < tamanio)
    {

        // 1. Calculamos las posiciones globales actuales en este ciclo
        int global_origen = base_vieja + bytes_movidos;
        int global_destino = base_nueva + bytes_movidos;

        // 2. Buscamos en qué sticks caen estas direcciones
        t_stick *stick_origen = buscar_stick_por_rango(tabla_de_sticks, global_origen);
        t_stick *stick_destino = buscar_stick_por_rango(tabla_de_sticks, global_destino);

        if (stick_origen == NULL || stick_destino == NULL)
        {
            log_error(logger, "Offset global fuera de rango de los sticks");
            return;
        }

        // 3. Calculamos cuánto espacio queda DISPONIBLE en el stick origen y en el destino
        int espacio_restante_origen = (stick_origen->base_global + stick_origen->tamanio) - global_origen;
        int espacio_restante_destino = (stick_destino->base_global + stick_destino->tamanio) - global_destino;

        // 4. Determinamos cuántos bytes vamos a mover en este bloque.
        int bytes_a_mover = tamanio - bytes_movidos;

        if (espacio_restante_origen < bytes_a_mover)
        {
            bytes_a_mover = espacio_restante_origen;
        }
        if (espacio_restante_destino < bytes_a_mover)
        {
            bytes_a_mover = espacio_restante_destino;
        }

        // 5. Calculamos los offsets locales (relativos al inicio de cada stick)
        int offset_local_origen = global_origen - stick_origen->base_global;
        int offset_local_destino = global_destino - stick_destino->base_global;

        // 6. Enviamos al stick origen la orden de leer
        enviar_y_eliminar_paquete(
            stick_origen->fd,
            OP_MEMORY_READ,
            &offset_local_origen,
            sizeof(int));
        t_paquete *paquete_leido = recibir_paquete_socket(stick_origen->fd);
        if (paquete_leido == NULL || paquete_leido->codigo_operacion != OP_OK)
        {
            log_error(logger, "Error al leer desde el stick origen");
            eliminar_paquete(paquete_leido);
            return;
        }

        // 7. Enviamos al stick destino la orden de escribir
        enviar_y_eliminar_paquete(
            stick_destino->fd,
            OP_MEMORY_WRITE,
            paquete_leido->buffer->stream,
            bytes_a_mover);
        t_paquete *paquete_escrito = recibir_paquete_socket(stick_destino->fd);
        if (paquete_escrito == NULL || paquete_escrito->codigo_operacion != OP_OK)
        {
            log_error(logger, "Error al escribir en el stick destino");
            eliminar_paquete(paquete_leido);
            eliminar_paquete(paquete_escrito);
            return;
        }
        // Limpiamos los paquetes recibidos
        eliminar_paquete(paquete_leido);
        eliminar_paquete(paquete_escrito);

        log_info(logger, "Movidos %d bytes de stick %s:%d (offset %d) a stick %s:%d (offset %d)",
                 bytes_a_mover,
                 stick_origen->ip, stick_origen->puerto, offset_local_origen,
                 stick_destino->ip, stick_destino->puerto, offset_local_destino);

        // 8. Sumamos lo que acabamos de mover y repetimos el ciclo si todavía quedan bytes
        bytes_movidos += bytes_a_mover;
    }
}

void *leer_memoria_stick(t_list *tabla_de_sticks, int direccion_global, int tamanio)
{
    char *resultado = malloc(tamanio);
    if (resultado == NULL)
        return NULL;

    int bytes_leidos = 0;

    while (bytes_leidos < tamanio)
    {
        int global_actual = direccion_global + bytes_leidos;

        t_stick *stick = buscar_stick_por_rango(tabla_de_sticks, global_actual);
        if (stick == NULL)
        {
            log_error(logger, "Dirección física %d fuera de rango de los sticks", global_actual);
            free(resultado);
            return NULL;
        }

        int espacio_restante_stick = (stick->base_global + stick->tamanio) - global_actual;
        int bytes_a_leer = tamanio - bytes_leidos;
        if (espacio_restante_stick < bytes_a_leer)
            bytes_a_leer = espacio_restante_stick;

        int offset_local = global_actual - stick->base_global;

        uint32_t offset_local_u32 = (uint32_t)offset_local;
        uint32_t bytes_a_leer_u32 = (uint32_t)bytes_a_leer;

        void *pedido = malloc(sizeof(uint32_t) * 2);
        memcpy(pedido, &offset_local_u32, sizeof(uint32_t));
        memcpy((char *)pedido + sizeof(uint32_t), &bytes_a_leer_u32, sizeof(uint32_t));

        if (enviar_y_eliminar_paquete(stick->fd, OP_MEMORY_READ, pedido, sizeof(uint32_t) * 2) <= 0)
        {
            log_error(logger, "Error al pedir lectura al stick %s:%d", stick->ip, stick->puerto);
            free(resultado);
            return NULL;
        }

        t_paquete *respuesta = recibir_paquete_socket(stick->fd);
        if (respuesta == NULL || respuesta->codigo_operacion != OP_OK || respuesta->buffer->size != bytes_a_leer_u32)
        {
            log_error(logger, "Error al leer del stick %s:%d", stick->ip, stick->puerto);
            eliminar_paquete(respuesta);
            free(resultado);
            return NULL;
        }

        memcpy(resultado + bytes_leidos, respuesta->buffer->stream, bytes_a_leer);
        eliminar_paquete(respuesta);

        bytes_leidos += bytes_a_leer;
    }

    return resultado;
}

int escribir_memoria_stick(t_list *tabla_de_sticks, int direccion_global, int tamanio, void *datos)
{
    int bytes_escritos = 0;

    while (bytes_escritos < tamanio)
    {
        int global_actual = direccion_global + bytes_escritos;

        t_stick *stick = buscar_stick_por_rango(tabla_de_sticks, global_actual);
        if (stick == NULL)
        {
            log_error(logger, "Dirección física %d fuera de rango de los sticks", global_actual);
            return -1;
        }

        int espacio_restante_stick = (stick->base_global + stick->tamanio) - global_actual;
        int bytes_a_escribir = tamanio - bytes_escritos;
        if (espacio_restante_stick < bytes_a_escribir)
            bytes_a_escribir = espacio_restante_stick;

        int offset_local = global_actual - stick->base_global;

        uint32_t offset_local_u32 = (uint32_t)offset_local;
        uint32_t bytes_a_escribir_u32 = (uint32_t)bytes_a_escribir;
        uint32_t size = sizeof(uint32_t) * 2 + bytes_a_escribir_u32;

        void *pedido = malloc(size);
        memcpy(pedido, &offset_local_u32, sizeof(uint32_t));
        memcpy((char *)pedido + sizeof(uint32_t), &bytes_a_escribir_u32, sizeof(uint32_t));
        memcpy((char *)pedido + sizeof(uint32_t) * 2, (char *)datos + bytes_escritos, bytes_a_escribir);

        if (enviar_y_eliminar_paquete(stick->fd, OP_MEMORY_WRITE, pedido, size) <= 0)
        {
            log_error(logger, "Error al pedir escritura al stick %s:%d", stick->ip, stick->puerto);
            return -1;
        }

        t_paquete *respuesta = recibir_paquete_socket(stick->fd);
        if (respuesta == NULL || respuesta->codigo_operacion != OP_OK)
        {
            log_error(logger, "Error al escribir en el stick %s:%d", stick->ip, stick->puerto);
            eliminar_paquete(respuesta);
            return -1;
        }
        eliminar_paquete(respuesta);

        bytes_escritos += bytes_a_escribir;
    }

    return 0;
}