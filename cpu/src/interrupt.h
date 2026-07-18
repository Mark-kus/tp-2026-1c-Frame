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

void iniciar_listener_interrupciones(int fd_interrupciones);
int check_interrupt(void);

/**
 * Le informan al listener que proceso esta corriendo, para que pueda descartar
 * interrupciones que apuntan a un PID que ya no es el actual.
 */
void interrupt_set_pid_actual(uint32_t pid);
void interrupt_clear_pid_actual(void);

/** Descarta interrupciones pendientes. Se llama antes de arrancar un proceso. */
void interrupt_drenar(void);

#endif
