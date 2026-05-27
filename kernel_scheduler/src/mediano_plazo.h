#ifndef MEDIANO_PLAZO_H_
#define MEDIANO_PLAZO_H_

// Incluir aquí todas las dependencias que usa el módulo
#include "main.h"
#include "estado_procesos.h"
#include "structs.h"
#include <commons/collections/list.h>
#include <stdbool.h>

// Inicializa la configuración de suspensión
void suspension_init(t_config *config);

// Crea un timer de suspensión para el PCB y lo registra por PID
void crear_timer_suspension(t_PCB *pcb);

// Elimina el timer de suspensión asociado al PCB, si existe
void eliminar_timer_suspension(t_PCB *pcb);

// Registrar que un proceso pasó a estado BLOCK (BLOQUEADO)
void bloquear_proceso(t_PCB *pcb);

// Registrar que un proceso salió de BLOCK y volvió a READY o SUSP. READY
void desbloquear_proceso(t_PCB *pcb);

#endif // MEDIANO_PLAZO_H_
