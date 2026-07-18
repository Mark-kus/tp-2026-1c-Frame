#ifndef KM_STICK_IO_H_
#define KM_STICK_IO_H_

#include <stdint.h>
#include <commons/collections/list.h>
#include <commons/log.h>
#include "gestor_sticks.h"

extern t_log *logger;


void *km_leer_rango_global(t_list *tabla_sticks, uint32_t base_global, uint32_t tamanio);

int km_escribir_rango_global(t_list *tabla_sticks, uint32_t base_global, uint32_t tamanio, const void *datos);

#endif
