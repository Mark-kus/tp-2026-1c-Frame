#ifndef GESTOR_SWAP_H_
#define GESTOR_SWAP_H_

#include <stdint.h>

extern int fd_swap;
extern uint32_t swap_size_total;
extern uint32_t swap_block_size;

// Mutex
void gestor_swap_init(void);

// Guarda fd y tamaños
void gestor_swap_registrar(int fd, uint32_t size_total, uint32_t block_size);

// Pide bloque, número y copia a buffer
int swap_leer_bloque(uint32_t nro_bloque, void *buffer_destino);

// Pide escribir una cantidad de bytes de contenido en bloque específico
int swap_escribir_bloque(uint32_t nro_bloque, void *contenido);

#endif
