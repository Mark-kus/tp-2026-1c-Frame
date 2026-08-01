#ifndef KM_CLIENTE_H
#define KM_CLIENTE_H

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <commons/log.h>
#include <mensajes.h>
#include <structs.h>

extern t_log *logger;

/**
 * Respuesta de Kernel Memory a un pedido. `stream` puede ser NULL si la respuesta
 * no traia payload util. Se libera con destruir_respuesta_km().
 */
typedef struct
{
    op_code codigo;
    void *stream;
    uint32_t size;
} t_respuesta_km;

/**
 * Descripcion: Libera una respuesta de Kernel Memory devuelta por km_solicitar()
 * (y su payload interno, si tenía).
 * @param respuesta Respuesta a destruir (puede ser NULL).
 * @return No retorna valor (void).
 */
void destruir_respuesta_km(t_respuesta_km *respuesta);

/**
 * Descripcion: Guarda el fd de la conexion de pedidos contra Kernel Memory y
 * habilita km_solicitar(). La llama conectar_sock() apenas termina el handshake.
 * @param fd Socket ya conectado y con el handshake resuelto contra Kernel Memory.
 * @return No retorna valor (void).
 */
void km_cliente_init(int fd);

/**
 * Descripcion: Bloquea hasta que km_cliente_init() haya corrido. Sirve para que
 * nadie mande pedidos (ni se cree el proceso inicial) antes de que la conexion exista.
 * @return No retorna valor (void).
 */
void km_cliente_esperar_listo(void);

/**
 * Descripcion: Punto unico de salida hacia Kernel Memory. Serializa los pedidos con un mutex
 * (KM atiende esta conexion con un solo hilo, de a un pedido por vez) y resuelve
 * el caso de OP_INFORMAR_COMPACTACION: si KM lo manda en el medio de un pedido,
 * se desalojan todas las CPUs, se le responde OP_OK y se sigue esperando la
 * respuesta final del pedido original. Toma posesion de `stream` (lo libera
 * siempre, incluso si falla el envio).
 * @param codigo Codigo de operacion del pedido.
 * @param stream Payload serializado del pedido (se libera siempre, sea cual sea el resultado).
 * @param size Tamaño en bytes de `stream`.
 * @return Respuesta de Kernel Memory, o NULL si se cayo la conexion o no habia una establecida.
 */
t_respuesta_km *km_solicitar(op_code codigo, void *stream, uint32_t size);

// ---------------------------------------------------------------------------
// Wrappers tipados
// ---------------------------------------------------------------------------

/**
 * Descripcion: Le avisa a KM que existe un proceso nuevo y cual es su pseudocodigo,
 * mandando OP_CREAR_PROCESO con PID, prioridad y path.
 * @param pid PID del proceso a crear.
 * @param prioridad Prioridad original del proceso.
 * @param path Ruta al archivo de pseudocodigo del proceso.
 * @return true si Kernel Memory confirmó la creación (OP_OK), false en caso contrario.
 */
bool km_crear_proceso(uint32_t pid, uint32_t prioridad, const char *path);

/**
 * Descripcion: Libera en KM todo lo que ocupa el proceso (segmentos, instrucciones,
 * contexto), mandando OP_FINALIZAR_PROCESO.
 * @param pid PID del proceso a finalizar.
 * @return true si Kernel Memory confirmó la liberación (OP_OK), false en caso contrario.
 */
bool km_finalizar_proceso(uint32_t pid);

/**
 * Descripcion: Le pide a Kernel Memory que cree un segmento de memoria para el
 * proceso, mandando OP_CREAR_SEGMENTO con PID, id de segmento y tamaño.
 * @param pid PID del proceso dueño del segmento.
 * @param sid Identificador del segmento a crear.
 * @param tamanio Tamaño en bytes del segmento.
 * @return true si Kernel Memory aceptó la creación (OP_OK), false en caso contrario.
 */
bool km_crear_segmento(uint32_t pid, uint32_t sid, uint32_t tamanio);

/**
 * Descripcion: Le pide a Kernel Memory que elimine un segmento de memoria del
 * proceso, mandando OP_ELIMINAR_SEGMENTO con PID e id de segmento.
 * @param pid PID del proceso dueño del segmento.
 * @param sid Identificador del segmento a eliminar.
 * @return true si Kernel Memory confirmó la eliminación (OP_OK), false en caso contrario.
 */
bool km_eliminar_segmento(uint32_t pid, uint32_t sid);

/**
 * Descripcion: Baja a SWAP los segmentos del proceso y libera su memoria
 * principal, mandando OP_SUSPENDER_PROCESO.
 * @param pid PID del proceso a suspender.
 * @return true si Kernel Memory confirmó la suspensión (OP_OK), false en caso contrario.
 */
bool km_suspender_proceso(uint32_t pid);

/**
 * Descripcion: Trae de SWAP los segmentos del proceso a memoria principal,
 * mandando OP_DESUSPENDER_PROCESO. Falla si no entra sin compactar.
 * @param pid PID del proceso a desuspender.
 * @return true si Kernel Memory confirmó la desuspensión (OP_OK), false en caso contrario.
 */
bool km_desuspender_proceso(uint32_t pid);

/**
 * Descripcion: Pregunta a Kernel Memory (OP_CONSULTAR_ESPACIO) si el proceso
 * suspendido entraria en memoria SIN compactar. No modifica nada.
 * @param pid PID del proceso suspendido a consultar.
 * @return true si el proceso entraría en memoria sin compactar, false en caso contrario o si falló el pedido.
 */
bool km_proceso_entra_sin_compactar(uint32_t pid);

/**
 * Descripcion: Lee `tamanio` bytes de la memoria del proceso `pid` a partir de la
 * direccion logica `dir_logica` (KM traduce [id_segmento | desplazamiento] con su
 * propia tabla de segmentos), mandando OP_MEMORY_READ.
 * @param pid PID del proceso cuya memoria se lee.
 * @param dir_logica Dirección lógica de inicio de la lectura.
 * @param tamanio Cantidad de bytes a leer.
 * @return Buffer malloc'd (el caller lo libera) con lo leido, o NULL si fallo (fuera de segmento, error de comunicacion, etc).
 */
void *km_leer_memoria(uint32_t pid, uint32_t dir_logica, uint32_t tamanio);

/**
 * Descripcion: Escribe `tamanio` bytes de `datos` en la memoria del proceso `pid`
 * a partir de la direccion logica `dir_logica`, mandando OP_MEMORY_WRITE.
 * @param pid PID del proceso cuya memoria se escribe.
 * @param dir_logica Dirección lógica de inicio de la escritura.
 * @param tamanio Cantidad de bytes de `datos` a escribir.
 * @param datos Buffer con los datos a escribir.
 * @return true si Kernel Memory confirmó la escritura (OP_OK), false en caso contrario.
 */
bool km_escribir_memoria(uint32_t pid, uint32_t dir_logica, uint32_t tamanio, void *datos);

#endif
