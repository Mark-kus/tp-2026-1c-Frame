#ifndef CICLO_DE_INSTRUCCION_H
#define CICLO_DE_INSTRUCCION_H

#include <commons/log.h>
#include "fetch.h"
#include "decode.h"
#include "execute.h"
#include <structs.h>
#include "interrupt.h"
#include "syscall.h"

extern t_log *logger;

/**
 * Descripcion: Ejecuta el ciclo de instrucción (fetch-decode-execute) de un proceso en
 * un loop hasta que ocurre una syscall, un error de comunicación, un segmentation fault
 * o una interrupción por quantum. En cada vuelta hace fetch de la instrucción en el PC
 * actual, la decodifica, y si es una syscall la deriva a procesar_syscall (retornando);
 * si no, la ejecuta con execute(), avanza el PC si la instrucción no lo modificó, y
 * chequea si hay una interrupción pendiente.
 * @param pcb Bloque de control del proceso en ejecución (registros y tabla de segmentos).
 * @param fd_memory File descriptor de la conexión con Kernel Memory.
 * @param fd_scheduler File descriptor de la conexión con el Kernel Scheduler.
 * @return Motivo por el cual terminó el ciclo (MOTIVO_SYSCALL, MOTIVO_ERROR, MOTIVO_SEG_FAULT o MOTIVO_QUANTUM).
 */
t_motivo_retorno ejecutar_ciclo(t_PCB *pcb, int fd_memory, int fd_scheduler);

#endif
