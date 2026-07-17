#ifndef ATENDER_SWAP_H_
#define ATENDER_SWAP_H_

#include <stdlib.h>
#include <string.h>
#include <commons/string.h>
#include <conexiones.h>
#include <mensajes.h>
#include "gestor_instrucciones.h"
#include <commons/log.h>

extern t_log *logger;

void *atender_swap(void *fd_conexion_ptr);

#endif
