#ifndef LARGO_PLAZO_H_
#define LARGO_PLAZO_H_

// Incluir aquí todas las dependencias que usa el módulo
#include "main.h"
#include "structs.h"
#include <commons/collections/queue.h>
#include <commons/log.h>
#include <stdlib.h>
#include <string.h>

// Inicializa el módulo de largo plazo
void largo_plazo_init(void);

// Ingresa un proceso desde NEW a READY y lo agrega a la cola de READY
void largo_plazo_ingresar_proceso(t_PCB *pcb);

#endif // LARGO_PLAZO_H_
