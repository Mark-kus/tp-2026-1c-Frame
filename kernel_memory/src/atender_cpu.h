#ifndef ATENDER_CPU_H_
#define ATENDER_CPU_H_

#include <stdlib.h>
#include <string.h>
#include <commons/string.h>
#include <conexiones.h>
#include <mensajes.h>
#include "gestor_instrucciones.h"
#include "gestor_contexto.h"
#include "gestor_segmentos.h"
#include "gestor_sticks.h"
#include <commons/log.h>

extern t_log *logger;
extern uint32_t TAM_MAX_SEGMENTO;

// Milisegundos a esperar antes de contestar una petición de instrucción.
extern uint32_t INSTRUCTION_DELAY;
extern t_list *tabla_de_sticks;
extern t_list *tabla_de_segmentos;

void *atender_cpu(void *fd_conexion_ptr);

#endif
