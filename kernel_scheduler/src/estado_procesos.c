#include "estado_procesos.h"

// Protege todas las lecturas/escrituras sobre listado_procesos. 
static pthread_mutex_t mutex_listado_procesos = PTHREAD_MUTEX_INITIALIZER;
t_listado_procesos listado_procesos = {0};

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

void bloquear_listado_procesos(void)
{
    pthread_mutex_lock(&mutex_listado_procesos);
}

void desbloquear_listado_procesos(void)
{
    pthread_mutex_unlock(&mutex_listado_procesos);
}

// OJO: estos dos son para los mutex de USUARIO, o sea los que crean los procesos con
// MUTEX_CREATE (ver mutex.c). No usarlos para los mutex internos del Scheduler: loguear
// cada toma de mutex_listado_procesos llenaba el log de ruido y tapaba los logs
// obligatorios, ademas de dar a entender que el proceso tomo un mutex de pseudocodigo.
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
    insertar_en_lista_de_estado(lista, estado, pcb);
    pthread_mutex_unlock(&mutex_listado_procesos);

    // Cada vez que un proceso entra a LISTO puede ser candidato a desalojar
    if (estado == LISTO)
        lanzar_chequeo_desalojo_cmn(pcb);

    return 0;
}

int agregar_proceso_a_estado_al_frente(t_estado_proceso estado, t_PCB *pcb)
{
    if (pcb == NULL)
        return -1;

    t_list *lista = obtener_lista_por_estado(estado);
    if (lista == NULL)
        return -1;

    pthread_mutex_lock(&mutex_listado_procesos);
    list_add_in_index(lista, 0, pcb);
    pthread_mutex_unlock(&mutex_listado_procesos);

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

    pthread_mutex_unlock(&mutex_listado_procesos);

    return resultado;
}

t_PCB *tomar_proximo_listo(void)
{
    t_list *lista_listos = obtener_lista_por_estado(LISTO);
    if (lista_listos == NULL)
        return NULL;

    pthread_mutex_lock(&mutex_listado_procesos);
    t_PCB *pcb = list_is_empty(lista_listos) ? NULL : list_remove(lista_listos, 0);
    pthread_mutex_unlock(&mutex_listado_procesos);

    return pcb;
}


int cambiar_estado(t_PCB *pcb, t_estado_proceso nuevo_estado)
{
    if (pcb == NULL)
        return -1;

    // Ya está en el estado destino: puede pasar cuando el desalojo (RR/CMN/
    // compactación) ya lo movió "optimistamente" antes de que llegue la
    // confirmación asíncrona de la CPU, que también llama a cambiar_estado().
    // Sin este corte, la segunda llamada re-insertaría el proceso al final
    // de la lista (o reordenado), pisando una inserción especial como la de
    // cambiar_estado_al_frente().
    if (pcb->estado == nuevo_estado)
        return 0;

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

int cambiar_estado_al_frente(t_PCB *pcb, t_estado_proceso nuevo_estado)
{
    if (pcb == NULL)
        return -1;

    if (pcb->estado == nuevo_estado)
        return 0;

    t_estado_proceso estado_anterior = pcb->estado;

    t_list *lista_destino = obtener_lista_por_estado(nuevo_estado);
    if (lista_destino == NULL)
        return -1;

    if (quitar_proceso_de_estado_por_pid(estado_anterior, pcb->PID) != 0)
        return -1;

    pthread_mutex_lock(&mutex_listado_procesos);
    list_add_in_index(lista_destino, 0, pcb);
    pthread_mutex_unlock(&mutex_listado_procesos);

    registrar_transicion(pcb, estado_anterior, nuevo_estado);

    return 0;
}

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