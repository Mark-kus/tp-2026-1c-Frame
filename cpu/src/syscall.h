#ifndef SYSCALL_H
#define SYSCALL_H

#include <commons/log.h>
#include <decode.h>
#include <structs.h>
#include <mensajes.h>
#include "contexto.h"

extern t_log *logger;

/**
 * Descripcion: Procesa una syscall ya decodificada: loguea su ejecución, incrementa el
 * PC, guarda el contexto actualizado en Kernel Memory (guardar_contexto) y envía la
 * syscall al Kernel Scheduler (OP_SYSCALL) junto con su nombre y argumentos. Para
 * STDIN/STDOUT los argumentos son nombres de registro y se resuelven a su valor antes
 * de enviarlos, ya que el Scheduler no tiene acceso a los registros de la CPU; el resto
 * de las syscalls ya reciben literales y se envían tal cual. No ejecuta la lógica de
 * ninguna syscall (mutex, mem_alloc, sleep, etc.), incluyendo EXIT: eso es
 * responsabilidad del Kernel Scheduler.
 * @param instruccion Instrucción decodificada correspondiente a la syscall a procesar.
 * @param pcb Bloque de control del proceso que invoca la syscall.
 * @param fd_memory File descriptor de la conexión con Kernel Memory.
 * @param fd_scheduler File descriptor de la conexión con el Kernel Scheduler.
 * @return 0 en éxito, -1 en error de comunicación con Kernel Memory o el Kernel Scheduler.
 */
int procesar_syscall(t_instruccion_decodificada instruccion, t_PCB *pcb, int fd_memory, int fd_scheduler);

#endif
