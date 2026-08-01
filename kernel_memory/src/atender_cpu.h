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

/**
 * Descripcion: Hilo atendido por Kernel Memory para una conexión de CPU. Procesa en loop
 * los pedidos de la CPU: identificación, fetch de instrucción (OP_PSEUDOCODE_READ),
 * solicitud/guardado de contexto de ejecución, pedido de layout de memoria (sticks) y
 * lectura/escritura de memoria (respondidas con OK ya que la lógica real la maneja el Scheduler).
 * @param fd_conexion_ptr Puntero a un int con el file descriptor del socket de la CPU conectada (se libera con free dentro de la función).
 * @return NULL siempre; el hilo termina al cerrarse la conexión o ante un error irrecuperable.
 */
void *atender_cpu(void *fd_conexion_ptr);

#endif
