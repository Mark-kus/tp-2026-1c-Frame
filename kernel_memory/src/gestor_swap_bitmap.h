#ifndef GESTOR_SWAP_BITMAP_H_
#define GESTOR_SWAP_BITMAP_H_

#include <stdint.h>
#include <commons/log.h>

extern t_log *logger;


//Inicializo bitmap de bloques con el tamaño total y tamaño de bloques
void gestor_swap_bitmap_init(uint32_t cant_bloques);

//Busco bloque libre, marco ocupado y lo devuelvo. Si falla, -1
int32_t gestor_swap_bitmap_asignar(void);

// Marco bloque como libre
void gestor_swap_bitmap_liberar(uint32_t nro_bloque);

// Informo cantidad de bloques libres
uint32_t gestor_swap_bitmap_libres(void);

void gestor_swap_bitmap_destroy(void);

#endif
