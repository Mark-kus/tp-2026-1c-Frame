#ifndef STDOUT_H_
#define STDOUT_H_

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <structs.h>
#include <commons/log.h>
#include <sys/socket.h>
#include "mensajes.h"

extern t_log *logger;

typedef struct
{
    uint32_t pid;
    uint32_t largo_texto;
    char* texto;
} t_stdout;

void atender_stdout(int fd_conexion, t_paquete* paquete);

#endif 