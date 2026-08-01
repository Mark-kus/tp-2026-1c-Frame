#ifndef INTERRUPT_H
#define INTERRUPT_H

#include <semaphore.h>
#include <commons/log.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <mensajes.h>
#include <structs.h>

extern t_log *logger;

typedef enum
{
    MOTIVO_SIN_INTERRUPCION,
    MOTIVO_QUANTUM,
    MOTIVO_SYSCALL, // Incluye EXIT: el Scheduler decide qué hacer según el nombre de la syscall
    MOTIVO_ERROR,   // Falla de comunicación (ej. fetch), no hay proceso que devolver
    MOTIVO_SEG_FAULT,
} t_motivo_retorno;

extern sem_t sem_interrupcion;

/**
 * Descripcion: Inicializa el semáforo sem_interrupcion y lanza en un hilo detenido
 * (detached) el listener que escucha por el socket de interrupciones del Kernel
 * Scheduler; cuando llega un OP_INTERRUPCION dirigido al PID actualmente en ejecución,
 * hace sem_post sobre sem_interrupcion.
 * @param fd_interrupciones File descriptor del socket de interrupciones con el Kernel Scheduler.
 * @return No retorna valor (void).
 */
void iniciar_listener_interrupciones(int fd_interrupciones);

/**
 * Descripcion: Verifica de forma no bloqueante si hay una interrupción pendiente,
 * consumiendo el semáforo sem_interrupcion con sem_trywait().
 * @return 1 si había una interrupción pendiente (y se consumió), 0 si no.
 */
int check_interrupt(void);

/**
 * Descripcion: Le informa al listener de interrupciones qué proceso está corriendo
 * actualmente, para que pueda descartar interrupciones que apuntan a un PID que ya no
 * es el actual.
 * @param pid PID del proceso que empieza a ejecutarse en la CPU.
 * @return No retorna valor (void).
 */
void interrupt_set_pid_actual(uint32_t pid);

/**
 * Descripcion: Marca que ya no hay un proceso en ejecución, para que el listener
 * descarte cualquier interrupción entrante hasta que se fije un nuevo PID actual.
 * @return No retorna valor (void).
 */
void interrupt_clear_pid_actual(void);

/**
 * Descripcion: Descarta interrupciones pendientes en sem_interrupcion, consumiéndolas
 * en un loop con sem_trywait(). Se llama antes de arrancar un proceso.
 * @return No retorna valor (void).
 */
void interrupt_drenar(void);

#endif
