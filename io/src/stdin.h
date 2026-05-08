#ifndef STDIN_H_
#define STDIN_H_

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <structs.h>
#include <commons/log.h>
#include <sys/socket.h>
#include "mensajes.h"

extern t_log *logger;

void *atender_solicitud(void *arg);
void eliminar_paquete(t_paquete* paquete);
void enviar_stdin_al_scheduler(int socket, int pid, char* buffer, int cantidad);
void atender_stdin(int fd_conexion, t_paquete *solicitud_kernel_scheduler);

typedef struct {
    int32_t pid;
    int32_t cantidad_a_leer;
} t_peticion_stdin;

#endif // STDIN_H_