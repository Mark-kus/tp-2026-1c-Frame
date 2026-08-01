#ifndef GESTOR_SWAP_H_
#define GESTOR_SWAP_H_

#include <stdint.h>

extern int fd_swap;
extern uint32_t swap_size_total;
extern uint32_t swap_block_size;

/**
 * Descripcion: Inicializa el mutex que protege el acceso concurrente a la conexión y los datos de Swap.
 * @return No retorna valor (void).
 */
void gestor_swap_init(void);

/**
 * Descripcion: Guarda de forma thread-safe el file descriptor de la conexión con Swap junto con el tamaño total y el tamaño de bloque informados por éste.
 * @param fd File descriptor del socket de la conexión con Swap.
 * @param size_total Tamaño total del espacio de swap, en bytes.
 * @param block_size Tamaño de cada bloque de swap, en bytes.
 * @return No retorna valor (void).
 */
void gestor_swap_registrar(int fd, uint32_t size_total, uint32_t block_size);

/**
 * Descripcion: Pide a Swap el contenido de un bloque (OP_SWAP_LEER_BLOQUE) y copia la respuesta al buffer destino.
 * @param nro_bloque Número de bloque de swap a leer.
 * @param buffer_destino Buffer (de al menos swap_block_size bytes) donde se copia el contenido leído.
 * @return 0 si la lectura se realizó con éxito, -1 si no hay conexión con Swap, se desconectó o devolvió error.
 */
int swap_leer_bloque(uint32_t nro_bloque, void *buffer_destino);

/**
 * Descripcion: Pide a Swap escribir swap_block_size bytes de contenido en un bloque específico (OP_SWAP_ESCRIBIR_BLOQUE).
 * @param nro_bloque Número de bloque de swap a escribir.
 * @param contenido Buffer con los datos (swap_block_size bytes) a escribir en el bloque.
 * @return 0 (o el status devuelto por Swap) si la escritura fue exitosa, -1 si no hay conexión con Swap, se desconectó o devolvió error.
 */
int swap_escribir_bloque(uint32_t nro_bloque, void *contenido);

#endif
