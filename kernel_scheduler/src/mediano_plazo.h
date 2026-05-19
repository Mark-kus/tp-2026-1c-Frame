#ifndef MEDIANO_PLAZO_H_
#define MEDIANO_PLAZO_H_

// Incluir aquí todas las dependencias que usa el módulo
#include "main.h"
#include "estado_procesos.h"
#include "structs.h"

// Registrar que un proceso pasó a estado BLOCK (BLOQUEADO)
void bloquear_proceso(t_PCB *pcb);

#endif // MEDIANO_PLAZO_H_
