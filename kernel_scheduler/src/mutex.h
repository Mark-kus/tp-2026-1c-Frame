#ifndef MUTEX_H_
#define MUTEX_H_

#include <stdbool.h>
#include <commons/log.h>
#include "structs.h"

extern t_log *logger;

// Inicializa el registro global de mutex. Llamar una sola vez al arrancar el Scheduler.
void mutex_registro_init(void);

// Crea un mutex nuevo (libre) si no existe uno con ese nombre. Si ya existe, no hace nada.
void mutex_crear(const char *nombre);

/**
 * Intenta tomar el mutex `nombre` para `pcb`.
 * Devuelve true si lo tomó (mutex estaba libre) y el proceso puede seguir ejecutando.
 * Devuelve false si quedó encolado esperando (el mutex ya estaba tomado); en ese caso,
 * si el dueño actual tiene menor prioridad que `pcb`, se le aplica herencia de
 * prioridades (Inversión de Prioridades).
 */
bool mutex_lock(const char *nombre, t_PCB *pcb);

/**
 * Libera el mutex `nombre`, tomado hasta ahora por `pcb`. Restaura la prioridad
 * original de `pcb` si la había heredado. Si había procesos esperando, le entrega
 * el mutex al primero de la cola (en el orden en que lo solicitaron) y lo devuelve
 * para que el caller lo pase a LISTO. Devuelve NULL si no había nadie esperando.
 */
t_PCB *mutex_unlock(const char *nombre, t_PCB *pcb);

/**
 * Libera TODOS los mutex que `pcb` tenga tomados y lo saca de las colas de espera de
 * los que estuviera aguardando. Se llama cuando el proceso termina, por el motivo que
 * sea (EXIT, SEG_FAULT, OUT_OF_MEMORY).
 *
 * Sin esto pasan dos cosas: un mutex que muere tomado no se libera nunca y todos sus
 * esperantes quedan bloqueados para siempre; y un proceso TERMINADO que quedó encolado
 * puede recibir el mutex en un unlock posterior, con lo cual desbloquear_proceso() lo
 * pasaría de TERMINADO a READY, resucitándolo.
 *
 * NO desbloquea a los que quedan habilitados: los devuelve para que el caller lo haga
 * una vez soltado el registro de mutex (desbloquear_proceso() toca las listas de estado
 * y puede terminar llamando a Kernel Memory).
 *
 * @param pcb Proceso que termina.
 * @return Lista de t_PCB* que quedaron habilitados, nunca NULL. El caller la libera con
 *         list_destroy() (los PCB no le pertenecen a la lista).
 */
t_list *mutex_liberar_todos_de(t_PCB *pcb);

#endif // MUTEX_H_
