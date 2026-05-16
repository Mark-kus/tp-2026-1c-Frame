#ifndef EXECUTE_H
#define EXECUTE_H

#include <decode.h>
#include <structs.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <registros.h>

void execute(t_instruccion_decodificada instruccion, t_PCB *pcb);

#endif