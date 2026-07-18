#ifndef GESTOR_SWAP_SEGMENTOS_H_
#define GESTOR_SWAP_SEGMENTOS_H_

#include <stdint.h>
#include <commons/collections/list.h>
#include <commons/log.h>

extern t_log *logger;


typedef struct
{
    uint32_t tamanio_real; 
    t_list *bloques;      
} t_segmento_swap;

void gestor_swap_segmentos_init(void);


void gestor_swap_segmentos_guardar(uint32_t pid, uint32_t indice_segmento,
                                    uint32_t tamanio_real,
                                    const uint32_t *bloques, uint32_t cantidad_bloques);


t_list *gestor_swap_segmentos_obtener(uint32_t pid);


void gestor_swap_segmentos_liberar_lista(t_list *lista);


void gestor_swap_segmentos_eliminar_pid(uint32_t pid);

void gestor_swap_segmentos_destroy(void);

#endif
