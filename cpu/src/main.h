#ifndef CPU_H_
#define CPU_H_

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
#include <decode.h>
#include <execute.h>
#include "fetch.h"
#include "interrupt.h"
#include "ciclo_de_instruccion.h"
#include "contexto.h"

extern t_log *logger;

#endif