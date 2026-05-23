#include "estado_procesos.h"

#include <commons/log.h>

static t_list *obtener_lista_por_estado(t_estado_proceso estado)
{
    switch (estado)
    {
    case NUEVO:
        return listado_procesos.NUEVO;
    case LISTO:
        return listado_procesos.LISTO;
    case EJECUTANDO:
        return listado_procesos.EJECUTANDO;
    case BLOQUEADO:
        return listado_procesos.BLOQUEADO;
    case SUSPENDIDO_LISTO:
        return listado_procesos.SUSPENDIDO_LISTO;
    case SUSPENDIDO_BLOQUEADO:
        return listado_procesos.SUSPENDIDO_BLOQUEADO;
    case TERMINADO:
        return listado_procesos.TERMINADO;
    default:
        return NULL;
    }
}

t_listado_procesos listado_procesos = {0};

void listado_procesos_init(void)
{
    if (listado_procesos.NUEVO == NULL)
        listado_procesos.NUEVO = list_create();
    if (listado_procesos.LISTO == NULL)
        listado_procesos.LISTO = list_create();
    if (listado_procesos.EJECUTANDO == NULL)
        listado_procesos.EJECUTANDO = list_create();
    if (listado_procesos.BLOQUEADO == NULL)
        listado_procesos.BLOQUEADO = list_create();
    if (listado_procesos.SUSPENDIDO_LISTO == NULL)
        listado_procesos.SUSPENDIDO_LISTO = list_create();
    if (listado_procesos.SUSPENDIDO_BLOQUEADO == NULL)
        listado_procesos.SUSPENDIDO_BLOQUEADO = list_create();
    if (listado_procesos.TERMINADO == NULL)
        listado_procesos.TERMINADO = list_create();
}

int agregar_proceso_a_estado(t_estado_proceso estado, t_PCB *pcb)
{
    if (pcb == NULL)
        return -1;

    t_list *lista = obtener_lista_por_estado(estado);
    if (lista == NULL)
        return -1;

    list_add(lista, pcb);

    return 0;
}

int quitar_proceso_de_estado_por_pid(t_estado_proceso estado, uint32_t pid)
{
    t_list *lista = obtener_lista_por_estado(estado);
    if (lista == NULL)
        return -1;

    int cantidad = list_size(lista);
    for (int indice = 0; indice < cantidad; indice++)
    {
        t_PCB *pcb = list_get(lista, indice);
        if (pcb != NULL && pcb->PID == pid)
        {
            return (list_remove(lista, indice) != NULL) ? 0 : -1;
        }
    }

    return -1;
}

/*
* Cambia el estado de un proceso, quitándolo de la lista del estado anterior, agregándolo a la lista del nuevo estado y modificando el campo estado del PCB.
* Si no se pudo quitar el proceso de la lista del estado anterior, no se hace ningún cambio. Si no se pudo agregar el proceso a la lista del nuevo estado,
* se vuelve a agregar el proceso a la lista del estado anterior.
* @param pcb: puntero al proceso cuyo estado se quiere cambiar
* @param nuevo_estado: enum del estado al que se quiere cambiar el proceso
* @return 0 si se pudo cambiar el estado, -1 si hubo un error
*/
int cambiar_estado(t_PCB *pcb, t_estado_proceso nuevo_estado)
{
    if (pcb == NULL)
        return -1;

    t_estado_proceso estado_anterior = pcb->estado;

    if (quitar_proceso_de_estado_por_pid(estado_anterior, pcb->PID) != 0)
        return -1;

    if (agregar_proceso_a_estado(nuevo_estado, pcb) != 0)
    {
        agregar_proceso_a_estado(estado_anterior, pcb);
        return -1;
    }

    pcb->estado = nuevo_estado;

    log_info(logger, "## (%d) Pasa del estado %s al estado %s", pcb->PID, estado_to_string(estado_anterior), estado_to_string(nuevo_estado));

    return 0;
}