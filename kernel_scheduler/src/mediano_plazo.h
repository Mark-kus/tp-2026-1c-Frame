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
 * Si el proceso está suspendido, lo trae de SWAP y lo deja en BLOCK: sigue bloqueado por
 * su IO, pero ya con sus segmentos en memoria principal. Devuelve true si quedó residente.
 *
 * Lo necesita el camino de STDIN. El resultado de la IO hay que escribirlo en la memoria
 * del proceso, y si se lo suspendió mientras esperaba el input del usuario sus segmentos
 * están en SWAP: la escritura fallaba con "fuera de segmento" y el texto ingresado se
 * perdía en silencio. Pasaba en TODA lectura que tardara más que SUSPENSION_TIMEOUT, o
 * sea siempre que hay una persona tipeando.
 *
 * Traerlo acá y no después de desbloquearlo también evita la carrera opuesta: si primero
 * lo pasáramos a READY, una CPU libre podría tomarlo y leer la posición antes de que se
 * haya escrito.
 *
 * La transición SUSP. BLOCK -> BLOCK es el "activate" del modelo de 7 estados: el proceso
 * recupera memoria pero sigue esperando el evento que lo bloqueó.
 */
bool traer_a_memoria_para_io(t_PCB *pcb);

/**
 * Se llama cada vez que se libera memoria (terminó un proceso, se conectó un stick,
 * terminó una compactación): recorre los suspendidos y pasa a READY los que entren.
 */
void intentar_desuspender_procesos(void);

#endif // MEDIANO_PLAZO_H_
