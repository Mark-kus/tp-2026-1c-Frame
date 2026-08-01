#ifndef CONTEXTO_H_
#define CONTEXTO_H_

#include <commons/log.h>
#include <mensajes.h>
#include <structs.h>
#include "interrupt.h"

extern t_log *logger;

/**
 * Descripcion: Solicita a Kernel Memory el contexto de ejecución de un proceso
 * (OP_SOLICITAR_CONTEXTO) y carga en el PCB los registros y la tabla de segmentos
 * recibidos, reemplazando la tabla de segmentos previa del PCB (si existía).
 * @param fd_memory File descriptor de la conexión con Kernel Memory.
 * @param pid PID del proceso cuyo contexto se solicita.
 * @param pcb Bloque de control del proceso donde se vuelcan los registros y la tabla de segmentos recibidos.
 * @return 0 en éxito, -1 en error de comunicación, opcode inesperado o payload inválido/trunco.
 */
int solicitar_contexto(int fd_memory, uint32_t pid, t_PCB *pcb);

/**
 * Descripcion: Notifica al Kernel Scheduler que la CPU terminó de ejecutar el proceso,
 * enviando el PID y el motivo de retorno. Usa el opcode CPU_FINISH si el motivo es
 * MOTIVO_SEG_FAULT o MOTIVO_ERROR, y CHECK_INTERRUPT en cualquier otro caso (incluye MOTIVO_QUANTUM).
 * @param fd_scheduler File descriptor de la conexión con el Kernel Scheduler.
 * @param pid PID del proceso que se devuelve.
 * @param motivo Motivo por el cual el proceso deja de ejecutarse en la CPU.
 * @return No retorna valor (void).
 */
void devolver_proceso_al_scheduler(int fd_scheduler, uint32_t pid, t_motivo_retorno motivo);

/**
 * Descripcion: Envía a Kernel Memory el contexto de ejecución actualizado de un proceso.
 * Protocolo: envía [uint32_t PID][t_registros] con OP_GUARDAR_CONTEXTO y espera
 * confirmación (OP_OK).
 * @param fd_memory File descriptor de la conexión con Kernel Memory.
 * @param pcb Bloque de control del proceso cuyo PID y registros se envían.
 * @return 0 en éxito, -1 en error de comunicación u opcode inesperado en la respuesta.
 */
int guardar_contexto(int fd_memory, t_PCB *pcb);

#endif
