#ifndef SLEEP_H_
#define SLEEP_H_

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <structs.h>
#include <commons/log.h>
#include <sys/socket.h>
#include <unistd.h>
#include "mensajes.h"

extern t_log *logger;

typedef struct
{
    uint32_t pid;
    uint32_t tiempo_sleep;
} t_sleep;

typedef struct
{
    uint32_t pid;
} t_mensaje_sleep;

void atender_sleep(int conexion, t_paquete* paquete);

#endif 