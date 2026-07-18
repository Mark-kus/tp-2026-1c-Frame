#ifndef KM_STICK_IO_H_
#define KM_STICK_IO_H_

#include <stdint.h>
#include <commons/collections/list.h>
#include <commons/log.h>
#include "gestor_sticks.h"

extern t_log *logger;


int leer_rango_global(t_list *tabla_sticks, int base_global, int tamanio, void *destino);


int escribir_rango_global(t_list *tabla_sticks, int base_global, int tamanio, const void *datos);

#endif
