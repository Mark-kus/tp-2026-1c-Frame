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

    pthread_mutex_init(&nuevo_stick->mutex_operacion, NULL);
    pthread_mutex_init(&nuevo_stick->mutex_respuesta, NULL);
    pthread_cond_init(&nuevo_stick->cond_respuesta, NULL);
    nuevo_stick->respuesta = NULL;
    nuevo_stick->esperando_respuesta = false;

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
/**
 * @brief Lee un rango de memoria global, fragmentando el pedido si cruza sticks.
 *
 * El protocolo de memory_stick para OP_MEMORY_READ es [uint32 dir][uint32 cantidad]
 * y responde con los datos crudos.
 *
 * @param tabla_de_sticks Lista de sticks.
 * @param base_global Direccion global de inicio.
 * @param tamanio Cantidad de bytes a leer.
 * @param destino Buffer del caller, con al menos `tamanio` bytes.
 * @return 0 si se leyo todo, -1 si hubo error.
 */
// Busca un stick por su fd. Lo necesita el hilo lector para saber a que buzon dejarle
// la respuesta de una operacion de memoria.
t_stick *buscar_stick_por_fd(t_list *lista, int fd)
{
    pthread_mutex_lock(&mutex_lista);

    t_stick *encontrado = NULL;
    for (int i = 0; i < list_size(lista); i++)
    {
        t_stick *stick = list_get(lista, i);
        if (stick->fd == fd)
        {
            encontrado = stick;
            break;
        }
    }

    pthread_mutex_unlock(&mutex_lista);
    return encontrado;
}

bool depositar_respuesta_stick(t_stick *stick, t_paquete *paquete)
{
    pthread_mutex_lock(&stick->mutex_respuesta);

    if (!stick->esperando_respuesta)
    {
        // Nadie pidio nada: el paquete no es una respuesta, lo maneja el llamador.
        pthread_mutex_unlock(&stick->mutex_respuesta);
        return false;
    }

    stick->respuesta = paquete;
    stick->esperando_respuesta = false;
    pthread_cond_signal(&stick->cond_respuesta);

    pthread_mutex_unlock(&stick->mutex_respuesta);
    return true;
}

// Manda un pedido al stick y espera la respuesta a traves del buzon. NO lee del socket:
// del socket lee unicamente el hilo de atender_stick.
static t_paquete *pedir_al_stick(t_stick *stick, op_code codigo, void *stream, uint32_t size)
{
    pthread_mutex_lock(&stick->mutex_respuesta);
    stick->esperando_respuesta = true;
    stick->respuesta = NULL;
    pthread_mutex_unlock(&stick->mutex_respuesta);

    if (enviar_y_eliminar_paquete(stick->fd, codigo, stream, size) == -1)
    {
        pthread_mutex_lock(&stick->mutex_respuesta);
        stick->esperando_respuesta = false;
        pthread_mutex_unlock(&stick->mutex_respuesta);
        return NULL;
    }

    pthread_mutex_lock(&stick->mutex_respuesta);
    while (stick->respuesta == NULL && stick->esperando_respuesta)
        pthread_cond_wait(&stick->cond_respuesta, &stick->mutex_respuesta);

    t_paquete *respuesta = stick->respuesta;
    stick->respuesta = NULL;
    pthread_mutex_unlock(&stick->mutex_respuesta);

    return respuesta;
}

int leer_rango_global(t_list *tabla_de_sticks, int base_global, int tamanio, void *destino)
{
    int bytes_leidos = 0;

    while (bytes_leidos < tamanio)
    {
        int global_actual = base_global + bytes_leidos;

        t_stick *stick = buscar_stick_por_rango(tabla_de_sticks, global_actual);
        if (stick == NULL)
        {
            log_error(logger, "Lectura global fuera de rango de los sticks (dir=%d)", global_actual);
            return -1;
        }

        int espacio_restante = (stick->base_global + stick->tamanio) - global_actual;
        int a_leer = tamanio - bytes_leidos;
        if (espacio_restante < a_leer)
            a_leer = espacio_restante;

        uint32_t offset_local = (uint32_t)(global_actual - stick->base_global);
        uint32_t cantidad = (uint32_t)a_leer;

        // El payload se arma en el heap: enviar_y_eliminar_paquete() libera lo que
        // recibe, asi que pasarle una variable de stack seria un free() invalido.
        void *pedido = malloc(sizeof(uint32_t) * 2);
        if (pedido == NULL)
            return -1;
        memcpy(pedido, &offset_local, sizeof(uint32_t));
        memcpy((char *)pedido + sizeof(uint32_t), &cantidad, sizeof(uint32_t));

        pthread_mutex_lock(&stick->mutex_operacion);
        t_paquete *respuesta = pedir_al_stick(stick, OP_MEMORY_READ, pedido, sizeof(uint32_t) * 2);
        pthread_mutex_unlock(&stick->mutex_operacion);

        if (respuesta == NULL || respuesta->codigo_operacion != OP_OK || respuesta->buffer->size < cantidad)
        {
            log_error(logger, "Error al leer desde el stick %s:%d", stick->ip, stick->puerto);
            eliminar_paquete(respuesta);
            return -1;
        }

        memcpy((char *)destino + bytes_leidos, respuesta->buffer->stream, cantidad);
        eliminar_paquete(respuesta);

        bytes_leidos += a_leer;
    }

    return 0;
}

/**
 * @brief Escribe un rango de memoria global, fragmentando si cruza sticks.
 *
 * El protocolo de memory_stick para OP_MEMORY_WRITE es
 * [uint32 dir][uint32 cantidad][datos].
 *
 * @param tabla_de_sticks Lista de sticks.
 * @param base_global Direccion global de inicio.
 * @param tamanio Cantidad de bytes a escribir.
 * @param origen Buffer con los datos.
 * @return 0 si se escribio todo, -1 si hubo error.
 */
int escribir_rango_global(t_list *tabla_de_sticks, int base_global, int tamanio, void *origen)
{
    int bytes_escritos = 0;

    while (bytes_escritos < tamanio)
    {
        int global_actual = base_global + bytes_escritos;

        t_stick *stick = buscar_stick_por_rango(tabla_de_sticks, global_actual);
        if (stick == NULL)
        {
            log_error(logger, "Escritura global fuera de rango de los sticks (dir=%d)", global_actual);
            return -1;
        }

        int espacio_restante = (stick->base_global + stick->tamanio) - global_actual;
        int a_escribir = tamanio - bytes_escritos;
        if (espacio_restante < a_escribir)
            a_escribir = espacio_restante;

        uint32_t offset_local = (uint32_t)(global_actual - stick->base_global);
        uint32_t cantidad = (uint32_t)a_escribir;

        uint32_t size_pedido = sizeof(uint32_t) * 2 + cantidad;
        void *pedido = malloc(size_pedido);
        if (pedido == NULL)
            return -1;

        memcpy(pedido, &offset_local, sizeof(uint32_t));
        memcpy((char *)pedido + sizeof(uint32_t), &cantidad, sizeof(uint32_t));
        memcpy((char *)pedido + sizeof(uint32_t) * 2, (char *)origen + bytes_escritos, cantidad);

        pthread_mutex_lock(&stick->mutex_operacion);
        t_paquete *respuesta = pedir_al_stick(stick, OP_MEMORY_WRITE, pedido, size_pedido);
        pthread_mutex_unlock(&stick->mutex_operacion);

        if (respuesta == NULL || respuesta->codigo_operacion != OP_OK)
        {
            log_error(logger, "Error al escribir en el stick %s:%d", stick->ip, stick->puerto);
            eliminar_paquete(respuesta);
            return -1;
        }

        eliminar_paquete(respuesta);
        bytes_escritos += a_escribir;
    }

    return 0;
}

void mover_segmento_en_stick(t_list *tabla_de_sticks, int base_vieja, int base_nueva, int tamanio)
{
    if (tamanio <= 0)
        return;

    // Se lee todo el segmento a un buffer intermedio y despues se escribe en su lugar
    // nuevo. Hacerlo en dos pasos evita pisar datos cuando el origen y el destino se
    // solapan, que es justo lo que pasa al compactar (los segmentos se corren hacia
    // atras sobre si mismos).
    void *buffer = malloc(tamanio);
    if (buffer == NULL)
    {
        log_error(logger, "No se pudo reservar %d bytes para mover el segmento", tamanio);
        return;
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

    if (leer_rango_global(tabla_de_sticks, base_vieja, tamanio, buffer) != 0)
    {
        free(buffer);
        return;
    }

    if (escribir_rango_global(tabla_de_sticks, base_nueva, tamanio, buffer) != 0)
    {
        free(buffer);
        return;
    }

    free(buffer);

    log_info(logger, "Movidos %d bytes de la dirección global %d a la %d", tamanio, base_vieja, base_nueva);
}