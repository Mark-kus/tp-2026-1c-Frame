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

/**
 * Descripcion: Atiende una solicitud de IO de tipo STDOUT: deserializa el paquete recibido, imprime por consola el texto asociado al PID, loguea inicio y fin de la IO, avisa el fin de la operación al Kernel Scheduler y libera la memoria reservada.
 * @param fd_conexion Socket de la conexión con el Kernel Scheduler usado para enviar el aviso de fin de IO.
 * @param paquete Paquete recibido del Kernel Scheduler que contiene, en su buffer, el PID, el largo del texto y el texto a imprimir.
 * @return No retorna valor (void).
 */
void atender_stdout(int fd_conexion, t_paquete* paquete);

#endif 