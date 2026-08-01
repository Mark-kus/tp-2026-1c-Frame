#ifndef SYSCALLS_H_
#define SYSCALLS_H_

#include <stdint.h>
#include "structs.h"
#include "corto_plazo.h"

/**
 * Solicitud de syscall ya deserializada, tal como la mandó la CPU en
 * OP_SYSCALL. Formato del wire (mismo que arma el módulo CPU):
 *   [uint32_t PID]
 *   [uint32_t largo_nombre][nombre]
 *   [uint32_t cantidad_argumentos]
 *     por cada argumento: [uint32_t largo_arg][arg]
 */
typedef struct
{
    uint32_t pid;
    char *nombre;
    char **argumentos;
    int cantidad_argumentos;
} t_solicitud_syscall;

/**
 * Descripcion: Deserializa el payload de un paquete OP_SYSCALL (PID, nombre de
 * la syscall y sus argumentos) armando un t_solicitud_syscall.
 * @param buffer Buffer con el payload crudo recibido de la CPU.
 * @return Solicitud de syscall deserializada (el caller la libera con destruir_solicitud_syscall()), o NULL si el paquete está malformado o truncado.
 */
t_solicitud_syscall *deserializar_syscall(t_buffer *buffer);

/**
 * Descripcion: Libera una solicitud de syscall deserializada (su nombre y
 * argumentos) devuelta por deserializar_syscall().
 * @param solicitud Solicitud a destruir (puede ser NULL).
 * @return No retorna valor (void).
 */
void destruir_solicitud_syscall(t_solicitud_syscall *solicitud);

/**
 * Descripcion: Punto de entrada del dispatcher de syscalls: loguea la solicitud y rutea
 * por nombre (vía string_a_instruccion, compartido con el módulo CPU) al
 * handler correspondiente.
 *
 * A diferencia de CPU_FINISH/CHECK_INTERRUPT, acá quién libera la CPU
 * depende de la syscall: EXIT y las que bloquean (IO, MUTEX_LOCK cuando el
 * mutex está tomado) llaman a liberar_cpu(); MUTEX_CREATE/UNLOCK, INIT_PROC,
 * MEM_FREE y MEM_ALLOC (cuando no finaliza el proceso) vuelven a despachar el
 * mismo proceso a la misma CPU sin liberarla, tal como pide el enunciado.
 * @param cpu CPU que atendió la syscall y que se libera o redespacha según el caso.
 * @param pcb Proceso que solicitó la syscall.
 * @param solicitud Solicitud de syscall ya deserializada (nombre y argumentos).
 * @return No retorna valor (void).
 */
void atender_syscall(t_cpu_context *cpu, t_PCB *pcb, t_solicitud_syscall *solicitud);

#endif
