#ifndef SCHEDULER_H_
#define SCHEDULER_H_

#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netdb.h>
#include <string.h>
#include <commons/config.h>
#include <commons/log.h>
#include <conexiones.h>
#include <pthread.h>
#include "conectar_sock.h"
#include "largo_plazo.h"
#include "mediano_plazo.h"
#include "corto_plazo.h"
#include "syscalls.h"
#include "mutex.h"
#include "structs.h"

// Modulos
#include <cliente_io.h>

// Logger global (definido en main.c)
extern t_log *logger;

#endif