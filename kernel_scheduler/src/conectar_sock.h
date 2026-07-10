#ifndef CONECTAR_SOCK_H_
#define CONECTAR_SOCK_H_

#include <stdlib.h>
#include <conexiones.h>
#include <commons/log.h>

extern t_log *logger;

void *conectar_sock(void *fd_sock_ptr);

#endif
