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

/**
 * Descripcion: Atiende una solicitud de IO de tipo SLEEP proveniente del Kernel Scheduler: deserializa el paquete recibido, bloquea al proceso simulado durante el tiempo indicado (usleep) y avisa el fin de la IO por el mismo socket.
 * @param conexion Socket de la conexión con el Kernel Scheduler por el cual se recibió la solicitud y se enviará el aviso de fin de IO.
 * @param paquete Paquete recibido del Kernel Scheduler que contiene, en su buffer, el PID y el tiempo de sleep en milisegundos.
 * @return No retorna valor (void).
 */
void atender_sleep(int conexion, t_paquete* paquete);

#endif 