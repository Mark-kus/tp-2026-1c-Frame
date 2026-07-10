#ifndef MEMORY_STICK_H_
#define MEMORY_STICK_H_

#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <commons/config.h>
#include <commons/log.h>
#include <conexiones.h>
#include "atender_sock.h"
#include "memoria.h"

extern t_log *logger;

int realizar_handshake_cliente(int socket_fd, role_code rol);

#endif