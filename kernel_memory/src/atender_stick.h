#ifndef ATENDER_STICK_H_
#define ATENDER_STICK_H_

#include <stdlib.h>
#include <string.h>
#include <commons/string.h>
#include <conexiones.h>
#include <mensajes.h>
#include "gestor_instrucciones.h"
#include "gestor_sticks.h"
#include "gestor_comunicaciones.h"
#include <commons/log.h>
#include <stdint.h>

extern t_log *logger;
extern t_list *sticks_conectados;

void *atender_stick(void *fd_conexion_ptr);

typedef struct
{
    int fd;
    char ip[INET_ADDRSTRLEN];
    uint16_t puerto;
} t_stick_args;

#endif
