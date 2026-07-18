#include "estado_procesos.h"

#include <commons/log.h>
#include <pthread.h>
#include "corto_plazo.h"

// Protege todas las lecturas/escrituras sobre listado_procesos. Se toma y libera
// dentro de cada funcion publica (no se mantiene tomado durante I/O de red), para
// que el despacho a distintas CPUs pueda seguir siendo concurrente.
static pthread_mutex_t mutex_listado_procesos = PTHREAD_MUTEX_INITIALIZER;

t_list *obtener_lista_por_estado(t_estado_proceso estado)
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

// Bajo CMN, LISTO se mantiene ordenada por prioridad_heredada (a menor valor, mayor
// prioridad) para que tomar_proximo_listo() siempre saque al proceso mas prioritario.
// EJECUTANDO no se ordena: el orden ahi no tiene sentido, un proceso ejecutando ya esta
// asignado a su CPU independientemente de su posicion en la lista.
static void insertar_en_lista_de_estado(t_list *lista, t_estado_proceso estado, t_PCB *pcb)
{
    bool ordenar_por_prioridad = estado == LISTO &&
                                  planificador != NULL &&
                                  planificador->algoritmo_actual == CMN;

    if (ordenar_por_prioridad)
        list_add_sorted(lista, pcb, comparar_prioridad);
    else
        list_add(lista, pcb);
}

static void registrar_transicion(t_PCB *pcb, t_estado_proceso estado_anterior, t_estado_proceso nuevo_estado)
{
    pcb->estado = nuevo_estado;
    log_info(logger, "## (%d) Pasa del estado %s al estado %s", pcb->PID, estado_to_string(estado_anterior), estado_to_string(nuevo_estado));
}

void log_mutex_tomado(uint32_t pid, const char *nombre_mutex)
{
    log_info(logger, "## (%d) Toma el Mutex %s", pid, nombre_mutex);
}

void log_mutex_liberado(uint32_t pid, const char *nombre_mutex)
{
    log_info(logger, "## (%d) Libera el Mutex %s", pid, nombre_mutex);
}

int agregar_proceso_a_estado(t_estado_proceso estado, t_PCB *pcb)
{
    if (pcb == NULL)
        return -1;

    t_list *lista = obtener_lista_por_estado(estado);
    if (lista == NULL)
        return -1;

    pthread_mutex_lock(&mutex_listado_procesos);
    log_mutex_tomado(pcb->PID, "mutex_listado_procesos");
    insertar_en_lista_de_estado(lista, estado, pcb);
    log_mutex_liberado(pcb->PID, "mutex_listado_procesos");
    pthread_mutex_unlock(&mutex_listado_procesos);

    // Cada vez que un proceso entra a LISTO puede ser candidato a desalojar por cola
    // mas prioritaria. El chequeo corre en su propio hilo (ver lanzar_chequeo_desalojo_cmn)
    // y es un no-op inmediato si el algoritmo activo no es CMN.
    if (estado == LISTO)
        lanzar_chequeo_desalojo_cmn(pcb);

    return 0;
}

int quitar_proceso_de_estado_por_pid(t_estado_proceso estado, uint32_t pid)
{
    t_list *lista = obtener_lista_por_estado(estado);
    if (lista == NULL)
        return -1;

    pthread_mutex_lock(&mutex_listado_procesos);
    log_mutex_tomado(pid, "mutex_listado_procesos");

    int resultado = -1;
    int cantidad = list_size(lista);
    for (int indice = 0; indice < cantidad; indice++)
    {
        t_PCB *pcb = list_get(lista, indice);
        if (pcb != NULL && pcb->PID == pid)
        {
            resultado = (list_remove(lista, indice) != NULL) ? 0 : -1;
            break;
        }
    }

    log_mutex_liberado(pid, "mutex_listado_procesos");
    pthread_mutex_unlock(&mutex_listado_procesos);

    return resultado;
}

t_PCB *tomar_proximo_listo(void)
{
    t_list *lista_listos = obtener_lista_por_estado(LISTO);
    if (lista_listos == NULL)
        return NULL;

    pthread_mutex_lock(&mutex_listado_procesos);
    // El PID recien se conoce una vez removido el primero de la lista, por eso el
    // log de "toma"/"libera" queda pegado a la remoción en vez de rodear todo el lock.
    t_PCB *pcb = list_is_empty(lista_listos) ? NULL : list_remove(lista_listos, 0);
    if (pcb != NULL)
    {
        log_mutex_tomado(pcb->PID, "mutex_listado_procesos");
        log_mutex_liberado(pcb->PID, "mutex_listado_procesos");
    }
    pthread_mutex_unlock(&mutex_listado_procesos);

    return pcb;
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

    registrar_transicion(pcb, estado_anterior, nuevo_estado);

    return 0;
}

// Para usar cuando el pcb ya fue removido de su lista anterior por el caller
// (tomar_proximo_listo()); solo hace falta insertarlo en el nuevo estado.
int mover_a_estado(t_PCB *pcb, t_estado_proceso nuevo_estado)
{
    if (pcb == NULL)
        return -1;

    t_estado_proceso estado_anterior = pcb->estado;

    if (agregar_proceso_a_estado(nuevo_estado, pcb) != 0)
        return -1;

    registrar_transicion(pcb, estado_anterior, nuevo_estado);

    return 0;
}