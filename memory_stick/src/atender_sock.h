#ifndef ATENDER_SOCK_H_
#define ATENDER_SOCK_H_

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>
#include <commons/log.h>
#include <conexiones.h>
#include <mensajes.h>
#include "memoria.h"

extern t_log *logger;

typedef struct
{
    int fd;
    t_memoria_stick *memoria;
    // Las CPUs se conectan de cero y hay que hacerles el handshake; la conexion con
    // Kernel Memory ya lo hizo en main(), asi que volver a leer un rol de ahi se comeria
    // el primer pedido real (OP_MEMORY_READ) creyendo que es un role_code.
    bool requiere_handshake;
} t_atender_args;

int notificar_tamanio_a_kernel_memory(int fd_kernel_memory, uint32_t tamanio_memoria);
void *atender_sock(void *args_ptr);
void atender_tarea(int fd, t_memoria_stick *memoria);

#endif
