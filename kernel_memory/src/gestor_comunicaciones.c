#include "gestor_comunicaciones.h"

pthread_mutex_t mutex_fd_scheduler;

void inicializar_semaforos()
{
    pthread_mutex_init(&mutex_fd_scheduler, NULL);
}

void wait_fd_scheduler()
{
    pthread_mutex_lock(&mutex_fd_scheduler);
}

void signal_fd_scheduler()
{
    pthread_mutex_unlock(&mutex_fd_scheduler);
}
