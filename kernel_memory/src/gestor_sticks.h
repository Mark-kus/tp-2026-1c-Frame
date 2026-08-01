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
 * Descripcion: Recorre la lista de sticks buscando aquel cuyo fd de socket coincide con el indicado (thread-safe).
 * @param lista Puntero a la lista de sticks.
 * @param fd File descriptor del socket del stick a buscar.
 * @return Puntero al stick encontrado, o NULL si ningún stick tiene ese fd.
 */
t_stick *buscar_stick_por_fd(t_list *lista, int fd);

/**
 * Descripcion: Deja la respuesta de una operación de memoria para el hilo que la está
 * esperando (setea stick->respuesta y despierta la condition variable). La llama el hilo
 * lector del stick (atender_stick).
 * @param stick Stick sobre el que se recibió el paquete de respuesta.
 * @param paquete Paquete recibido del stick a entregar como respuesta.
 * @return true si había alguien esperando (y por lo tanto el paquete quedó entregado), false si el paquete no era para nadie y lo tiene que manejar el llamador.
 */
bool depositar_respuesta_stick(t_stick *stick, t_paquete *paquete);

/**
 * Descripcion: Inicializa el mutex que protege la lista de sticks y crea la lista vacía que la representa.
 * @return Puntero a la nueva lista (t_list*) vacía de sticks.
 */
t_list *inicializar_tabla_sticks();

/**
 * Descripcion: Crea un nuevo stick y lo agrega al final de la lista, calculando su base
 * global automáticamente (0 si la lista está vacía, o base_global + tamanio del último stick
 * en caso contrario), e inicializando sus mutex y condition variable de sincronización (thread-safe).
 * @param lista Puntero a la lista donde se agregará el stick.
 * @param ip Cadena de caracteres que representa la dirección IP del stick.
 * @param puerto Número de puerto de escucha del stick.
 * @param tamanio Tamaño total del rango de memoria que abarcará el nuevo stick.
 * @param fd File descriptor del socket asociado al stick.
 * @return No retorna valor (void).
 */
void agregar_stick(t_list *lista, char *ip, int puerto, int tamanio, int fd);

/**
 * Descripcion: Elimina y destruye (liberando su ip y su memoria) el stick de la lista cuyo fd coincide con el indicado (thread-safe).
 * @param lista Puntero a la lista de sticks.
 * @param fd File descriptor del socket del stick que se desea eliminar.
 * @return No retorna valor (void).
 */
void eliminar_stick_por_fd(t_list *lista, int fd);

/**
 * Descripcion: Busca y retorna el primer stick cuyo rango de direcciones globales
 * (base_global <= numero < base_global + tamanio) incluye al número pasado por parámetro (thread-safe).
 * @param lista Puntero a la lista donde se va a buscar.
 * @param numero Dirección global que se desea ubicar dentro de algún rango de stick.
 * @return Puntero al stick encontrado, o NULL si ningún rango abarca el número.
 */
t_stick *buscar_stick_por_rango(t_list *lista, int numero);

/**
 * Descripcion: Destruye la lista de sticks por completo, liberando cada stick restante (ip y struct) y finalmente el mutex que la protegía.
 * @param lista Puntero a la lista que será destruida.
 * @return No retorna valor (void).
 */
void destruir_lista(t_list *lista);

/**
 * Descripcion: Suma el tamaño de todos los sticks de la lista para calcular la memoria total disponible (thread-safe).
 * @param lista Puntero a la lista de sticks.
 * @param memoria_total Puntero donde se deja el tamaño total acumulado en bytes.
 * @return No retorna valor (void).
 */
void calcular_memoria_total(t_list *lista, uint32_t *memoria_total);

/**
 * Descripcion: Lee un rango de memoria global, ubicando el/los sticks correspondientes y
 * fragmentando el pedido en varias lecturas si el rango cruza de un stick a otro. Es una de
 * las primitivas físicas que usan la compactación y la suspensión a swap.
 * @param tabla_de_sticks Puntero a la lista de sticks.
 * @param base_global Dirección física global desde donde empezar a leer.
 * @param tamanio Cantidad de bytes a leer.
 * @param destino Buffer donde se copian los bytes leídos.
 * @return 0 si la operación se completó, -1 si hubo error (dirección fuera de rango o fallo del stick).
 */
int leer_rango_global(t_list *tabla_de_sticks, int base_global, int tamanio, void *destino);

/**
 * Descripcion: Escribe un rango de memoria global, ubicando el/los sticks correspondientes y
 * fragmentando el pedido en varias escrituras si el rango cruza de un stick a otro. Es una de
 * las primitivas físicas que usan la compactación y la suspensión a swap.
 * @param tabla_de_sticks Puntero a la lista de sticks.
 * @param base_global Dirección física global desde donde empezar a escribir.
 * @param tamanio Cantidad de bytes a escribir.
 * @param origen Buffer con los datos a escribir.
 * @return 0 si la operación se completó, -1 si hubo error (dirección fuera de rango o fallo del stick).
 */
int escribir_rango_global(t_list *tabla_de_sticks, int base_global, int tamanio, void *origen);

/**
 * Descripcion: Obtiene la cantidad de sticks registrados y un arreglo con el tamaño de cada uno, en el mismo orden que la lista (thread-safe).
 * @param lista Puntero a la lista de sticks.
 * @param out_cantidad Puntero a la variable donde se guardará la cantidad de sticks.
 * @param out_sizes Puntero a la variable donde se guardará el arreglo de tamaños (reservado con malloc, a liberar por el caller).
 * @return No retorna valor (void).
 */
void obtener_sticks_y_tamanios(t_list *lista, uint32_t *out_cantidad, uint32_t **out_sizes);

/**
 * Descripcion: Serializa el layout de sticks que la CPU necesita para poder CONECTARSE a
 * ellos, no sólo para conocer sus tamaños.
 *
 * Formato:
 *   [uint32 cantidad]
 *   por cada stick: [uint32 tamanio][uint32 puerto][uint32 largo_ip][ip sin '\0']
 *
 * El orden es el de la lista, que es el mismo en el que se calcularon las base_global
 * (agregar_stick() siempre appendea al final), así que el índice i del payload es el
 * stick i del espacio de direcciones global.
 * @param lista Puntero a la lista de sticks.
 * @param out_size Puntero donde se deja el tamaño en bytes del payload.
 * @return Buffer reservado con malloc (lo libera el caller) con el payload serializado, o NULL si falló la reserva de memoria.
 */
void *serializar_layout_sticks(t_list *lista, uint32_t *out_size);

/**
 * Descripcion: Mueve físicamente un bloque de memoria de una base global a otra: lo lee
 * completo a un buffer intermedio y lo vuelve a escribir en la base nueva, mapeando las
 * direcciones globales a los sticks correspondientes y fragmentando el movimiento si el
 * segmento se cruza de sticks. La usa la compactación de memoria.
 * @param tabla_de_sticks Puntero a la lista de sticks.
 * @param base_vieja Base física global original del segmento.
 * @param base_nueva Nueva base física global del segmento.
 * @param tamanio Tamaño total del segmento a mover.
 * @return No retorna valor (void).
 */
void mover_segmento_en_stick(t_list *tabla_de_sticks, int base_vieja, int base_nueva, int tamanio);

#endif