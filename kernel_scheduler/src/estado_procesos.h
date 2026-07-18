#ifndef ESTADO_PROCESOS_H_
#define ESTADO_PROCESOS_H_

#include "structs.h"
#include <commons/collections/list.h>
#include <commons/log.h>

extern t_log *logger;

typedef struct
{
    t_list *NUEVO;
    t_list *LISTO;
    t_list *EJECUTANDO;
    t_list *BLOQUEADO;
    t_list *SUSPENDIDO_LISTO;
    t_list *SUSPENDIDO_BLOQUEADO;
    t_list *TERMINADO;
} t_listado_procesos;

extern t_listado_procesos listado_procesos;

// Log obligatorio de toma/liberación de un mutex interno del scheduler (no confundir con
// los Mutex simulados del lenguaje de scripting). nombre_mutex identifica la variable
// pthread_mutex_t (p. ej. "mutex_listado_procesos", "cpu->mutex").
void log_mutex_tomado(uint32_t pid, const char *nombre_mutex);
void log_mutex_liberado(uint32_t pid, const char *nombre_mutex);

void listado_procesos_init(void);
int agregar_proceso_a_estado(t_estado_proceso estado, t_PCB *pcb);
int quitar_proceso_de_estado_por_pid(t_estado_proceso estado, uint32_t pid);
int cambiar_estado(t_PCB *pcb, t_estado_proceso nuevo_estado);
t_list *obtener_lista_por_estado(t_estado_proceso estado);

// Saca de forma atomica al primer proceso de LISTO (o NULL si no hay ninguno).
// El PCB queda sin pertenecer a ninguna lista hasta que se llame a mover_a_estado().
t_PCB *tomar_proximo_listo(void);

// Variante de cambiar_estado() para cuando el pcb ya fue removido de su lista anterior
// (p. ej. por tomar_proximo_listo()), evitando que se lo intente remover dos veces.
int mover_a_estado(t_PCB *pcb, t_estado_proceso nuevo_estado);

#endif // ESTADO_PROCESOS_H_
