#ifndef GESTOR_STICKS_H_
#define GESTOR_STICKS_H_

#include <stdlib.h>
#include <stdbool.h>
#include <commons/collections/list.h>
#include <commons/string.h>
#include <commons/log.h>
#include <pthread.h>
#include <stdint.h>
#include <mensajes.h>

extern t_log *logger;

typedef struct
{
    char *ip;
    int puerto;
    int base_global;
    int tamanio;
    int fd;

    // El socket del stick lo lee UN SOLO hilo: el de atender_stick. Si el hilo que
    // hace una lectura/escritura de memoria tambien leyera, los dos se robarian los
    // paquetes entre si. Entonces: el que opera manda el pedido y espera acá; el hilo
    // lector deja la respuesta en `respuesta` y lo despierta.
    pthread_mutex_t mutex_operacion; // una operacion de memoria por vez sobre este stick
    pthread_mutex_t mutex_respuesta;
    pthread_cond_t cond_respuesta;
    t_paquete *respuesta;
    bool esperando_respuesta;
} t_stick;

/**
 * @brief Deja la respuesta de una operacion de memoria para el hilo que la esta
 *        esperando. La llama el hilo lector del stick (atender_stick).
 *
 * @return true si habia alguien esperando (y por lo tanto el paquete quedo entregado),
 *         false si el paquete no era para nadie y lo tiene que manejar el llamador.
 */
t_stick *buscar_stick_por_fd(t_list *lista, int fd);
bool depositar_respuesta_stick(t_stick *stick, t_paquete *paquete);

/**
 * @brief Crea e inicializa la estructura de la lista y el semáforo (Mutex) para acceso concurrente.
 *
 * Hace uso de list_create() de la biblioteca commons.
 *
 * @return t_list* Retorna un puntero a la nueva lista vacía.
 */
t_list *inicializar_tabla_sticks();

/**
 * @brief Agrega un nuevo stick al final de la lista calculando su base global automáticamente (thread-safe).
 *
 * Verifica si la lista contiene sticks usando list_is_empty(). Si está vacía, la base inicial es 0.
 * En caso contrario, obtiene el último stick con list_get() y calcula la nueva base sumando
 * la base_global y el tamanio de dicho stick. Todo el bloque está protegido por Mutex.
 *
 * @param lista Puntero a la lista donde se agregará el stick.
 * @param ip Cadena de caracteres que representa la dirección IP.
 * @param puerto Número de puerto del stick.
 * @param tamanio Tamaño total del rango que abarcará el nuevo stick.
 * @param fd File descriptor del socket asociado al stick.
 */
void agregar_stick(t_list *lista, char *ip, int puerto, int tamanio, int fd);

/**
 * @brief Elimina y destruye un stick específico de la lista buscando por su fd (thread-safe).
 *
 * Utiliza list_remove_and_destroy_by_condition() para iterar de manera segura
 * mediante Mutex y liberar la memoria automáticamente usando 'destruir_stick' al encontrar coincidencia.
 *
 * @param lista Puntero a la lista original.
 * @param fd El número de fd del stick que se desea eliminar.
 */
void eliminar_stick_por_fd(t_list *lista, int fd);

/**
 * @brief Busca y retorna el primer stick cuyo rango incluya al número pasado por parámetro (thread-safe).
 *
 * Utiliza list_find() [8, 9] para iterar la lista protegida por Mutex evaluando si el
 * número entra en el bloque (base <= número < base + tamaño).
 *
 * @param lista Puntero a la lista donde se va a buscar.
 * @param numero El número que se desea verificar en los rangos.
 * @return t_stick* Puntero al stick encontrado. Retorna NULL si ningún rango abarca el número.
 */
t_stick *buscar_stick_por_rango(t_list *lista, int numero);

/**
 * @brief Destruye la lista por completo, liberando la memoria restante y el semáforo.
 *
 * Utiliza list_destroy_and_destroy_elements() [1, 10] invocando la función destructora
 * por cada stick que aún permanezca en la estructura. Finalmente destruye el Mutex.
 *
 * @param lista Puntero a la lista que será destruida.
 */
void destruir_lista(t_list *lista);

void calcular_memoria_total(t_list *lista, uint32_t *memoria_total);

/**
 * @brief Lee/escribe un rango de memoria global fragmentando el pedido si cruza sticks.
 *        Son las primitivas fisicas que usan la compactacion y la suspension a swap.
 *
 * @return 0 si la operacion se completo, -1 si hubo error.
 */
int leer_rango_global(t_list *tabla_de_sticks, int base_global, int tamanio, void *destino);
int escribir_rango_global(t_list *tabla_de_sticks, int base_global, int tamanio, void *origen);

/**
 * @brief Obtiene la lista de sticks y sus tamaños.
 *
 * @param lista Puntero a la lista de sticks.
 * @param out_cantidad Puntero a la variable donde se guardará la cantidad de sticks.
 * @param out_sizes Puntero a la variable donde se guardará el arreglo de tamaños.
 * @return void* Puntero al arreglo de tamaños.
 */
void obtener_sticks_y_tamanios(t_list *lista, uint32_t *out_cantidad, uint32_t **out_sizes);

/**
 * @brief Serializa el layout de sticks que la CPU necesita para poder CONECTARSE a
 *        ellos, no sólo para conocer sus tamaños.
 *
 * Formato:
 *   [uint32 cantidad]
 *   por cada stick: [uint32 tamanio][uint32 puerto][uint32 largo_ip][ip sin '\0']
 *
 * El orden es el de la lista, que es el mismo en el que se calcularon las base_global
 * (agregar_stick() siempre appendea al final), así que el índice i del payload es el
 * stick i del espacio de direcciones global.
 *
 * Antes se mandaban sólo los tamaños y la CPU sacaba los puertos de su propio archivo
 * de configuración: con eso era imposible que se conectara a un stick que se enchufó
 * después de que la CPU arrancara.
 *
 * @param lista Puntero a la lista de sticks.
 * @param out_size Puntero donde se deja el tamaño en bytes del payload.
 * @return Buffer reservado con malloc (lo libera el caller), o NULL si falló.
 */
void *serializar_layout_sticks(t_list *lista, uint32_t *out_size);

/**
 * @brief Se encarga de mapear las direcciones globales a los sticks correspondientes
 * y fragmentar el movimiento si el segmento se cruza de sticks.
 *
 * @param tabla_de_sticks Puntero a la lista de sticks.
 * @param base_vieja Base original global.
 * @param base_nueva Nueva base global.
 * @param tamanio Tamaño total del segmento a mover.
 */
void mover_segmento_en_stick(t_list *tabla_de_sticks, int base_vieja, int base_nueva, int tamanio);

#endif