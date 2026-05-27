#include "interrupt.h"
#include <mensajes.h>
#include <structs.h>
#include <pthread.h>
#include <stdlib.h>

sem_t sem_interrupcion;

static void *listener_interrupciones(void *fd_ptr)
{
    int fd = *((int *)fd_ptr);
    free(fd_ptr);

    t_paquete *paquete;
    while ((paquete = recibir_paquete_socket(fd)) != NULL)
    {
        if (paquete->codigo_operacion == OP_INTERRUPCION)
        {
            log_info(logger, "## Interrupcion recibida del Scheduler");
            sem_post(&sem_interrupcion);
        }
        eliminar_paquete(paquete);
    }

    /* Si salimos del loop, cerramos el descriptor para evitar fugas */
    close(fd);
    return NULL;
}

void iniciar_listener_interrupciones(int fd_interrupciones)
{
    sem_init(&sem_interrupcion, 0, 0);

    int *fd_ptr = malloc(sizeof(int));
    *fd_ptr = fd_interrupciones;

    pthread_t hilo;
    pthread_create(&hilo, NULL, listener_interrupciones, fd_ptr);
    pthread_detach(hilo);
}

int check_interrupt(void)
{
    return sem_trywait(&sem_interrupcion) == 0;
}
