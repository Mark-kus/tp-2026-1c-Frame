#ifndef ATENDER_SOCK_H_
#define ATENDER_SOCK_H_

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
} t_atender_args;

int notificar_tamanio_a_kernel_memory(int fd_kernel_memory, uint32_t tamanio_memoria);
void *atender_sock(void *args_ptr);
void atender_tarea(int fd, t_memoria_stick *memoria);
int procesar_handshake_servidor(
    int socket_fd,
    role_code *rol_cliente);

#endif
