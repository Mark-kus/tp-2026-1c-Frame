#ifndef MEDIANO_PLAZO_H_
#define MEDIANO_PLAZO_H_

// Incluir aquí todas las dependencias que usa el módulo
#include "main.h"
#include "estado_procesos.h"
#include "structs.h"

// Inicializa la configuración del módulo de mediano plazo
void mediano_plazo_init(t_config *config);

// Registrar que un proceso pasó a estado BLOCK (BLOQUEADO)
void bloquear_proceso(t_PCB *pcb);

#endif // MEDIANO_PLAZO_H_
