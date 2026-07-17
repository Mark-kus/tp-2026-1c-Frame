#ifndef CICLO_DE_INSTRUCCION_H
#define CICLO_DE_INSTRUCCION_H

#include <commons/log.h>
#include "fetch.h"
#include "decode.h"
#include "execute.h"
#include <structs.h>
#include "interrupt.h"
#include "syscall.h"

extern t_log *logger;

t_motivo_retorno ejecutar_ciclo(t_PCB *pcb, int fd_memory, int *fds_sticks, int cantidad_sticks, int fd_scheduler);

#endif
