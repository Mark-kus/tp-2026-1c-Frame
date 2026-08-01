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
extern t_list *tabla_de_sticks;

/**
 * Descripcion: Hilo atendido por Kernel Memory para una conexión de Memory Stick. Registra
 * el stick al recibir OP_AGREGAR_STICK (avisando al Scheduler el nuevo tamaño total de
 * memoria) y, si el socket se cae, lo elimina de la tabla de sticks e informa la corrupción
 * al Scheduler. Las respuestas a pedidos de memoria en curso se entregan al hilo que las
 * está esperando (depositar_respuesta_stick) en lugar de procesarse acá.
 * @param fd_conexion_ptr Puntero a un t_stick_args con el fd, ip y puerto del stick conectado (se libera con free dentro de la función).
 * @return NULL siempre; el hilo termina cuando se cierra la conexión con el stick.
 */
void *atender_stick(void *fd_conexion_ptr);

typedef struct
{
    int fd;
    char ip[INET_ADDRSTRLEN];
    uint16_t puerto;
} t_stick_args;

#endif
