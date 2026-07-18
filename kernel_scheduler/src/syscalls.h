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
 * Deserializa el payload de un paquete OP_SYSCALL.
 * Devuelve NULL si el paquete está malformado o truncado.
 */
t_solicitud_syscall *deserializar_syscall(t_buffer *buffer);

void destruir_solicitud_syscall(t_solicitud_syscall *solicitud);

/**
 * Punto de entrada del dispatcher de syscalls: loguea la solicitud y rutea
 * por nombre (vía string_a_instruccion, compartido con el módulo CPU) al
 * handler correspondiente.
 *
 * A diferencia de CPU_FINISH/CHECK_INTERRUPT, acá quién libera la CPU
 * depende de la syscall: EXIT y las que bloquean (IO, MUTEX_LOCK cuando el
 * mutex está tomado) llaman a liberar_cpu(); MUTEX_CREATE/UNLOCK y (a
 * futuro) las de memoria vuelven a despachar el mismo proceso a la misma
 * CPU sin liberarla, tal como pide el enunciado.
 *
 * Implementado en esta pasada: EXIT y Mutex (create/lock/unlock, con
 * herencia de prioridades). IO y memoria son stubs: bloquean/reencolan el
 * proceso mínimamente correcto para el estado, pero no disparan la
 * operación real todavía (queda para una próxima pasada).
 */
void atender_syscall(t_cpu_context *cpu, t_PCB *pcb, t_solicitud_syscall *solicitud);

#endif // SYSCALLS_H_
