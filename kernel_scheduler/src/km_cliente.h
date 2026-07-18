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

void destruir_respuesta_km(t_respuesta_km *respuesta);

/**
 * Guarda el fd de la conexion de pedidos contra Kernel Memory y habilita km_solicitar().
 * La llama conectar_sock() apenas termina el handshake.
 */
void km_cliente_init(int fd);

/**
 * Bloquea hasta que km_cliente_init() haya corrido. Sirve para que nadie mande
 * pedidos (ni se cree el proceso inicial) antes de que la conexion exista.
 */
void km_cliente_esperar_listo(void);

/**
 * Punto unico de salida hacia Kernel Memory. Serializa los pedidos con un mutex
 * (KM atiende esta conexion con un solo hilo, de a un pedido por vez) y resuelve
 * el caso de OP_INFORMAR_COMPACTACION: si KM lo manda en el medio de un pedido,
 * se desalojan todas las CPUs, se le responde OP_OK y se sigue esperando la
 * respuesta final del pedido original.
 *
 * Toma posesion de `stream` (lo libera siempre, incluso si falla el envio).
 * Devuelve NULL si se cayo la conexion.
 */
t_respuesta_km *km_solicitar(op_code codigo, void *stream, uint32_t size);

// ---------------------------------------------------------------------------
// Wrappers tipados
// ---------------------------------------------------------------------------

/** Le avisa a KM que existe un proceso nuevo y cual es su pseudocodigo. */
bool km_crear_proceso(uint32_t pid, uint32_t prioridad, const char *path);

/** Libera en KM todo lo que ocupa el proceso (segmentos, instrucciones, contexto). */
bool km_finalizar_proceso(uint32_t pid);

bool km_crear_segmento(uint32_t pid, uint32_t sid, uint32_t tamanio);
bool km_eliminar_segmento(uint32_t pid, uint32_t sid);

/** Baja a SWAP los segmentos del proceso y libera su memoria principal. */
bool km_suspender_proceso(uint32_t pid);

/** Trae de SWAP los segmentos del proceso. Falla si no entra sin compactar. */
bool km_desuspender_proceso(uint32_t pid);

/** Pregunta si el proceso suspendido entraria en memoria SIN compactar. No modifica nada. */
bool km_proceso_entra_sin_compactar(uint32_t pid);

/**
 * Lee `tamanio` bytes de la memoria del proceso `pid` a partir de la direccion
 * logica `dir_logica` (KM traduce [id_segmento | desplazamiento] con su propia
 * tabla de segmentos). Devuelve un buffer malloc'd (el caller lo libera) con lo
 * leido, o NULL si fallo (fuera de segmento, error de comunicacion, etc).
 */
void *km_leer_memoria(uint32_t pid, uint32_t dir_logica, uint32_t tamanio);

/**
 * Escribe `tamanio` bytes de `datos` en la memoria del proceso `pid` a partir
 * de la direccion logica `dir_logica`. Devuelve true en exito.
 */
bool km_escribir_memoria(uint32_t pid, uint32_t dir_logica, uint32_t tamanio, void *datos);

#endif
