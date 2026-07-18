#ifndef GESTOR_SUSPENSION_H_
#define GESTOR_SUSPENSION_H_

#include <stdint.h>
#include <commons/collections/list.h>
#include <commons/log.h>
#include "gestor_segmentos.h"

extern t_log *logger;


int suspender_proceso(uint32_t pid, t_list *tabla_segmentos, t_list *tabla_sticks);


int des_suspender_proceso(uint32_t pid, t_list *tabla_segmentos, t_list *tabla_sticks, t_algoritmo algoritmo);

#endif
