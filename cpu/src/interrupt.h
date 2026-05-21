#ifndef INTERRUPT_H
#define INTERRUPT_H

#include <semaphore.h>
#include <commons/log.h>

extern t_log *logger;

typedef enum
{
    MOTIVO_SIN_INTERRUPCION,
    MOTIVO_QUANTUM,
    MOTIVO_SYSCALL,
    MOTIVO_EXIT,
} t_motivo_retorno;

extern sem_t sem_interrupcion;

void iniciar_listener_interrupciones(int fd_interrupciones);
int check_interrupt(void);

#endif
