#include "sleep.h"
#include "main.h"




t_sleep *deserializar_paquete_sleep(t_buffer *buffer);
void *serializar_mensaje(uint32_t pid);


void *atender_sleep(void *conexion)
{
    int fd_conexion = *(int *)conexion; // Casteo a int* y desreferencio. Uso void* para poder usar esto en threads
    free(conexion);

    while (1)
    {
        t_paquete *paquete = recibir_paquete_socket(fd_conexion);

        if (paquete == NULL)
        {
            log_error(logger, "Kernel desconectado o error en recv");
            break;
        }

        t_sleep *sleep_proceso = deserializar_paquete_sleep(paquete->buffer);
        interfaz_io_sleep(sleep_proceso, fd_conexion);
        free(sleep_proceso);
        eliminar_paquete(paquete);
    }
    return NULL;
}

void interfaz_io_sleep(t_sleep *sleep, int socket)
{
    log_info(logger, "## PID: %d Inicio de IO\n", sleep->pid);

    log_info(logger, "## PID: %d Haciendo sleep por %d milisegundos", sleep->pid, sleep->tiempo_sleep);
    usleep(sleep->tiempo_sleep * 1000);

    log_info(logger, "## PID: %d Fin de IO", sleep->pid);

    avisar_fin_io(socket, sleep->pid);
}

void avisar_fin_io(int socket, uint32_t pid)
{
    void *stream_ptr = serializar_mensaje(pid);

    t_buffer *buffer_ptr = malloc(sizeof(t_buffer));
    buffer_ptr->size=sizeof(uint32_t);
    buffer_ptr->stream=stream_ptr;
    t_paquete *paquete_ptr = malloc(sizeof(t_paquete));
    paquete_ptr->codigo_operacion=OP_SLEEP;
    paquete_ptr->buffer=buffer_ptr;

    enviar_paquete(socket,paquete_ptr);

    eliminar_paquete(paquete_ptr);
}

/*------------FUNCIONES AUXILIARES A REVISAR----------- */
t_sleep *deserializar_paquete_sleep(t_buffer *buffer)
{
    t_sleep *sleep = malloc(sizeof(t_sleep));

    void *stream = buffer->stream;

    memcpy(&(sleep->pid), stream, sizeof(uint32_t));
    stream += sizeof(uint32_t);
    memcpy(&(sleep->tiempo_sleep), stream, sizeof(uint32_t));

    return sleep;
}// Propia de cada io


void *serializar_mensaje(uint32_t pid)
{
    void *stream = malloc(sizeof(uint32_t));
    memcpy(stream, &pid, sizeof(uint32_t));
    return stream;
}// Propia de cada io