#ifndef SYSCALL_H
#define SYSCALL_H

#include <commons/log.h>
#include <decode.h>
#include <structs.h>
#include <mensajes.h>
#include "contexto.h"

extern t_log *logger;

/**
 * Procesa una syscall ya decodificada: loguea su ejecución, incrementa el PC,
 * guarda el contexto actualizado en Kernel Memory y devuelve el proceso al
 * Kernel Scheduler (OP_SYSCALL) junto con el nombre de la syscall solicitada
 * y sus argumentos. Para STDIN/STDOUT los argumentos son nombres de registro
 * y se resuelven a su valor antes de enviarlos, ya que el Scheduler no tiene
 * acceso a los registros de la CPU; el resto de las syscalls ya reciben
 * literales y se envían tal cual.
 *
 * No ejecuta la lógica de ninguna syscall (mutex, mem_alloc, sleep, etc.):
 * eso es responsabilidad del Kernel Scheduler. EXIT se trata como una
 * syscall más, delegando también en el Scheduler la decisión de finalizar
 * el proceso.
 *
 * @return 0 en éxito, -1 en error de comunicación con Kernel Memory o el
 *         Kernel Scheduler.
 */
int procesar_syscall(t_instruccion_decodificada instruccion, t_PCB *pcb, int fd_memory, int fd_scheduler);

#endif
