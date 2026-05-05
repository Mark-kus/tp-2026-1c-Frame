#ifndef HANDSHAKE_IO_H_
#define HANDSHAKE_IO_H_

#include <commons/log.h>
#include <commons/config.h>
#include <conexiones.h>

extern t_log* logger;
extern t_config* configuracion;

int handshake_io();

#endif