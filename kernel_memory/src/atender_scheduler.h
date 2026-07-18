#ifndef ATENDER_SCHEDULER_H_
#define ATENDER_SCHEDULER_H_

#include <stdlib.h>
#include <string.h>
#include <commons/string.h>
#include <conexiones.h>
#include <mensajes.h>
#include "gestor_contexto.h"
#include "gestor_instrucciones.h"
#include "gestor_segmentos.h"
#include "gestor_sticks.h"
#include <commons/log.h>

extern t_log *logger;
extern t_list *tabla_de_segmentos;
extern t_list *tabla_de_sticks;
extern t_algoritmo ALLOCATION_STRATEGY;
extern uint32_t TAM_MAX_SEGMENTO;

void *atender_scheduler(void *fd_conexion_ptr);

#endif
