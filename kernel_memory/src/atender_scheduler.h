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

/**
 * Descripcion: Hilo atendido por Kernel Memory para la conexión principal del Scheduler.
 * Procesa en loop los pedidos: lectura/escritura de memoria por dirección lógica, creación
 * y finalización de procesos, suspensión/desuspensión a swap, consulta de espacio libre y
 * creación/eliminación de segmentos (compactando la memoria si hace falta).
 * @param fd_conexion_ptr Puntero a un int con el file descriptor del socket del Scheduler (se libera con free dentro de la función).
 * @return NULL siempre; el hilo termina al cerrarse la conexión o ante un error irrecuperable.
 */
void *atender_scheduler(void *fd_conexion_ptr);

/**
 * Descripcion: Hilo de la conexión de eventos con el Scheduler (ROLE_KERNEL_SCHEDULER_EVENTOS).
 * Por ese canal Kernel Memory solo escribe (avisos de tamaño y de corrupción); este hilo
 * existe para sostener el socket, descartar cualquier paquete que llegue por él y darse
 * cuenta si el Scheduler se cae (dejando fd_scheduler en -1).
 * @param fd_conexion_ptr Puntero a un int con el file descriptor del socket de eventos del Scheduler (se libera con free dentro de la función).
 * @return NULL siempre, cuando se cierra la conexión.
 */
void *atender_scheduler_eventos(void *fd_conexion_ptr);

#endif
