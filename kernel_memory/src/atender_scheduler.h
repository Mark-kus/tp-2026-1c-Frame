#ifndef ATENDER_SCHEDULER_H_
#define ATENDER_SCHEDULER_H_

#include <stdlib.h>
#include <string.h>
#include <commons/string.h>
#include <conexiones.h>
#include <mensajes.h>
#include "gestor_instrucciones.h"
#include "gestor_segmentos.h"
#include <commons/log.h>

extern t_log *logger;

void *atender_scheduler(void *fd_conexion_ptr);

#endif
