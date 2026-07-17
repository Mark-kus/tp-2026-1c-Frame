#ifndef GESTOR_SEGMENTOS_H_
#define GESTOR_SEGMENTOS_H_

#include <stdint.h>
#include <commons/collections/dictionary.h>
#include <commons/log.h>
#include <structs.h>

extern t_log *logger;

// ============================================================================
// TABLAS DE SEGMENTOS POR PID
// ============================================================================

void gestor_segmentos_init(uint32_t tam_max_segmento);

// Devuelve la tabla de segmentos del PID (por copia). Si el PID no tiene tabla,
// devuelve una tabla vacía (cantidad=0, entradas=NULL) e inicializa una entrada
// vacía persistente para futuras consultas.
t_tabla_segmentos gestor_segmentos_obtener(uint32_t pid);

// Reemplaza (o crea) la tabla de segmentos del PID. Toma copia del array de entradas.
void gestor_segmentos_guardar(uint32_t pid, const t_entrada_segmento *entradas, uint32_t cantidad);

void gestor_segmentos_destroy(void);

// ============================================================================
// LAYOUT GLOBAL DE MEMORIA (TAM_MAX_SEGMENTO + sticks registrados)
// ============================================================================

// Devuelve el TAM_MAX_SEGMENTO configurado (definido en gestor_segmentos_init).
uint32_t gestor_segmentos_get_tam_max(void);

// Se llama cuando un memory_stick notifica su tamaño al conectarse.
// Los sticks quedan almacenados en orden de registración.
void gestor_segmentos_registrar_stick(uint32_t size_bytes);

// Devuelve un array recién alocado con los sizes de sticks registrados.
// El caller debe hacer free(). *out_cantidad se completa con la longitud.
// Devuelve NULL si no hay sticks registrados (out_cantidad = 0).
uint32_t *gestor_segmentos_get_sticks(uint32_t *out_cantidad);

#endif
