#ifndef CICLO_DE_INSTRUCCION_H
#define CICLO_DE_INSTRUCCION_H

#include <structs.h>
#include "interrupt.h"

t_motivo_retorno ejecutar_ciclo(t_PCB *pcb, int fd_memory, int fd_stick);

#endif
