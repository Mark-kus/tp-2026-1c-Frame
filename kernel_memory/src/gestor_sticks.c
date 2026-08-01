#include "gestor_sticks.h"

int fd_a_borrar;
int numero_a_buscar;

pthread_mutex_t mutex_lista;

t_list *inicializar_tabla_sticks()
{
    pthread_mutex_init(&mutex_lista, NULL);
    return list_create();
}

void agregar_stick(t_list *lista, char *ip, int puerto, int tamanio, int fd)
{
    int nueva_base = 0;

    pthread_mutex_lock(&mutex_lista);

    if (!list_is_empty(lista))
    {

        int indice_ultimo = list_size(lista) - 1;

        t_stick *ultimo_stick = (t_stick *)list_get(lista, indice_ultimo);

        nueva_base = ultimo_stick->base_global + ultimo_stick->tamanio;
    }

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

    list_add(lista, nuevo_stick);

    pthread_mutex_unlock(&mutex_lista);
}

static bool _es_el_stick_a_borrar(void *ptr)
{
    t_stick *stick = (t_stick *)ptr;
    return stick->fd == fd_a_borrar;
}

static void destruir_stick(void *ptr)
{
    t_stick *stick = (t_stick *)ptr;
    free(stick->ip);
    free(stick);
}

void eliminar_stick_por_fd(t_list *lista, int fd)
{

    pthread_mutex_lock(&mutex_lista);

    fd_a_borrar = fd;
    list_remove_and_destroy_by_condition(lista, _es_el_stick_a_borrar, destruir_stick);

    pthread_mutex_unlock(&mutex_lista);
}

bool _rango_acepta_numero(void *ptr)
{
    t_stick *stick = (t_stick *)ptr;
    int limite_superior = stick->base_global + stick->tamanio;

    return (numero_a_buscar >= stick->base_global) && (numero_a_buscar < limite_superior);
}

t_stick *buscar_stick_por_rango(t_list *lista, int numero)
{

    pthread_mutex_lock(&mutex_lista);

    numero_a_buscar = numero;
    t_stick *stick_encontrado = (t_stick *)list_find(lista, _rango_acepta_numero);

    pthread_mutex_unlock(&mutex_lista);

    return stick_encontrado;
}

void destruir_lista(t_list *lista)
{

    pthread_mutex_lock(&mutex_lista);
    list_destroy_and_destroy_elements(lista, destruir_stick);
    pthread_mutex_unlock(&mutex_lista);

    pthread_mutex_destroy(&mutex_lista);
}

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

void *serializar_layout_sticks(t_list *lista, uint32_t *out_size)
{
    pthread_mutex_lock(&mutex_lista);

    uint32_t cantidad = (uint32_t)list_size(lista);

    uint32_t total = sizeof(uint32_t);
    for (uint32_t i = 0; i < cantidad; i++)
    {
        t_stick *stick = list_get(lista, i);
        total += sizeof(uint32_t) * 3 + (uint32_t)strlen(stick->ip);
    }

    void *payload = malloc(total);
    if (payload == NULL)
    {
        pthread_mutex_unlock(&mutex_lista);
        if (out_size != NULL)
            *out_size = 0;
        return NULL;
    }

    char *cursor = payload;
    memcpy(cursor, &cantidad, sizeof(uint32_t));
    cursor += sizeof(uint32_t);

    for (uint32_t i = 0; i < cantidad; i++)
    {
        t_stick *stick = list_get(lista, i);

        uint32_t tamanio = (uint32_t)stick->tamanio;
        uint32_t puerto = (uint32_t)stick->puerto;
        uint32_t largo_ip = (uint32_t)strlen(stick->ip);

        memcpy(cursor, &tamanio, sizeof(uint32_t));
        cursor += sizeof(uint32_t);
        memcpy(cursor, &puerto, sizeof(uint32_t));
        cursor += sizeof(uint32_t);
        memcpy(cursor, &largo_ip, sizeof(uint32_t));
        cursor += sizeof(uint32_t);
        memcpy(cursor, stick->ip, largo_ip);
        cursor += largo_ip;
    }

    pthread_mutex_unlock(&mutex_lista);

    if (out_size != NULL)
        *out_size = total;

    return payload;
}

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

        pthread_mutex_unlock(&stick->mutex_respuesta);
        return false;
    }

    stick->respuesta = paquete;
    stick->esperando_respuesta = false;
    pthread_cond_signal(&stick->cond_respuesta);

    pthread_mutex_unlock(&stick->mutex_respuesta);
    return true;
}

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

    void *buffer = malloc(tamanio);
    if (buffer == NULL)
    {
        log_error(logger, "No se pudo reservar %d bytes para mover el segmento", tamanio);
        return;
    }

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
