#ifndef ATENDER_SOCK_H_
#define ATENDER_SOCK_H_

#include <stdlib.h>
#include <conexiones.h>
#include <commons/log.h>

extern t_log *logger;

void *atender_sock(void *fd_conexion_ptr);

#endif