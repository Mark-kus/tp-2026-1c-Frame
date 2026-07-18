#ifndef MEDIANO_PLAZO_H_
#define MEDIANO_PLAZO_H_

// Incluir aquí todas las dependencias que usa el módulo
#include <pthread.h>
#include <unistd.h>
#include <commons/config.h>
#include "estado_procesos.h"
#include "structs.h"
#include <commons/collections/list.h>
#include <stdbool.h>

extern t_log *logger;

// Inicializa la configuración de suspensión
void mediano_plazo_init(t_config *config);

// Crea un timer de suspensión para el PCB y lo registra por PID
void crear_timer_suspension(t_PCB *pcb);

// Elimina el timer de suspensión asociado al PCB, si existe
void eliminar_timer_suspension(t_PCB *pcb);

// Registrar que un proceso pasó a estado BLOCK (BLOQUEADO)
void bloquear_proceso(t_PCB *pcb);

// Registrar que un proceso salió de BLOCK y volvió a READY o SUSP. READY
void desbloquear_proceso(t_PCB *pcb);

/**
 * Se llama cada vez que se libera memoria (terminó un proceso, se conectó un stick,
 * terminó una compactación): recorre los suspendidos y pasa a READY los que entren.
 */
void intentar_desuspender_procesos(void);

#endif // MEDIANO_PLAZO_H_
