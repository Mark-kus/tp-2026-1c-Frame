#ifndef CLIENTE_IO_H_
#define CLIENTE_IO_H_

#include <commons/log.h>
#include <commons/config.h>
#include <conexiones.h>
#include <sys/socket.h>
#include "atender_sock.h"
#include "structs.h"
#include "mensajes.h"

void *solicitar_stdin(void *fd_conexion_ptr);
void *solicitar_io(void *fd_conexion_ptr);

typedef struct {
    int32_t pid;
    int32_t cantidad_a_leer;
} t_peticion_stdin;

#endif



