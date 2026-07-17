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

t_motivo_retorno ejecutar_ciclo(t_PCB *pcb, int fd_memory, int fd_stick, int fd_scheduler);

#endif
