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

void listado_procesos_init(void);
int agregar_proceso_a_estado(t_estado_proceso estado, t_PCB *pcb);
int quitar_proceso_de_estado_por_pid(t_estado_proceso estado, uint32_t pid);
int cambiar_estado(t_PCB *pcb, t_estado_proceso nuevo_estado);
t_list *obtener_lista_por_estado(t_estado_proceso estado);

#endif // ESTADO_PROCESOS_H_
