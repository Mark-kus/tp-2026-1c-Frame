#ifndef ATENDER_SCHEDULER_H_
#define ATENDER_SCHEDULER_H_

#include <stdlib.h>
#include <string.h>
#include <commons/string.h>
#include <conexiones.h>
#include <mensajes.h>
#include "gestor_comunicaciones.h"
#include "gestor_contexto.h"
#include "gestor_instrucciones.h"
#include "gestor_segmentos.h"
#include "gestor_sticks.h"
#include "gestor_suspension.h"
#include <commons/log.h>

extern t_log *logger;
extern t_list *tabla_de_segmentos;
extern t_list *tabla_de_sticks;
extern t_algoritmo ALLOCATION_STRATEGY;
extern uint32_t TAM_MAX_SEGMENTO;

// Milisegundos a esperar antes de dar por finalizada una compactación.
extern uint32_t COMPACTION_DELAY;

void *atender_scheduler(void *fd_conexion_ptr);

/**
 * Hilo de la conexion de eventos con el Scheduler (ROLE_KERNEL_SCHEDULER_EVENTOS).
 * Por ese canal Kernel Memory solo escribe (avisos de tamaño y de corrupcion); este
 * hilo existe para sostener el socket y enterarse si el Scheduler se cae.
 */
void *atender_scheduler_eventos(void *fd_conexion_ptr);

#endif
