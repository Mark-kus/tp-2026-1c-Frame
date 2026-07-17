#ifndef GESTOR_COMUNICACIONES_H_
#define GESTOR_COMUNICACIONES_H_

#include <pthread.h>
#include <commons/collections/list.h>

extern int fd_scheduler;

void inicializar_semaforos();
void wait_fd_scheduler();
void signal_fd_scheduler();

#endif