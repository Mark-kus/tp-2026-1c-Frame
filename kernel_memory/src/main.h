#ifndef KERNELMEMORY_H_
#define KERNELMEMORY_H_

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <commons/log.h>
#include <commons/config.h>
#include <pthread.h>
#include <conexiones.h>
#include "atender_cpu.h"
#include "atender_scheduler.h"
#include "atender_stick.h"
#include "atender_swap.h"
#include "gestor_swap.h"
#include "gestor_instrucciones.h"
#include "gestor_sticks.h"
#include "gestor_comunicaciones.h"
#include "gestor_segmentos.h"

extern t_log *logger;

#endif