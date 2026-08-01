#include "interrupt.h"

sem_t sem_interrupcion;

// PID que esta ejecutando esta CPU en este momento (0 = ninguno). Sirve para
// descartar una interrupcion que llego tarde y ya no corresponde al proceso
// cargado: sin esto, la interrupcion se le aplicaria al proceso siguiente.
static uint32_t pid_en_ejecucion = 0;
static bool hay_proceso_cargado = false;
static pthread_mutex_t mutex_pid_ejecucion = PTHREAD_MUTEX_INITIALIZER;

void interrupt_set_pid_actual(uint32_t pid)
{
    pthread_mutex_lock(&mutex_pid_ejecucion);
    pid_en_ejecucion = pid;
    hay_proceso_cargado = true;
    pthread_mutex_unlock(&mutex_pid_ejecucion);
}

void interrupt_clear_pid_actual(void)
{
    pthread_mutex_lock(&mutex_pid_ejecucion);
    hay_proceso_cargado = false;
    pthread_mutex_unlock(&mutex_pid_ejecucion);
}

void interrupt_drenar(void)
{
    // Se descartan interrupciones viejas antes de arrancar un proceso nuevo: una
    // que haya quedado sin consumir (p. ej. porque llego durante una syscall) le
    // caeria al proceso que viene, que no tiene nada que ver.
    while (sem_trywait(&sem_interrupcion) == 0)
        ;
}

static void *listener_interrupciones(void *fd_ptr)
{
    int fd = *((int *)fd_ptr);
    free(fd_ptr);

    t_paquete *paquete;
    while ((paquete = recibir_paquete_socket(fd)) != NULL)
    {
        if (paquete->codigo_operacion == OP_INTERRUPCION &&
            paquete->buffer->size >= sizeof(uint32_t) * 2)
        {
            uint32_t pid_interrumpido;
            uint32_t motivo;
            memcpy(&pid_interrumpido, paquete->buffer->stream, sizeof(uint32_t));
            memcpy(&motivo, (char *)paquete->buffer->stream + sizeof(uint32_t), sizeof(uint32_t));

            pthread_mutex_lock(&mutex_pid_ejecucion);
            bool es_para_el_proceso_actual = hay_proceso_cargado && pid_interrumpido == pid_en_ejecucion;
            pthread_mutex_unlock(&mutex_pid_ejecucion);

            if (es_para_el_proceso_actual)
            {
                // El texto exacto "## Interrupción recibida" es log obligatorio: el
                // detalle va aparte para no ensuciar la línea que se busca al corregir.
                log_info(logger, "## Interrupción recibida");
                log_debug(logger, "## Interrupción del Scheduler (PID %u, motivo %u)",
                         pid_interrumpido, motivo);
                sem_post(&sem_interrupcion);
            }
            else
            {
                log_debug(logger, "## Interrupcion descartada: era para el PID %u y no es el que se esta ejecutando",
                          pid_interrumpido);
            }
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
