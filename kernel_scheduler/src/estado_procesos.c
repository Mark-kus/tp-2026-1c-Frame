#include "estado_procesos.h"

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

static void insertar_sin_lock(t_estado_proceso estado, t_PCB *pcb, bool al_frente)
{
    t_list *lista = obtener_lista_por_estado(estado);

    if (al_frente)
    {
        list_add_in_index(lista, 0, pcb);
        return;
    }

    bool ordenar_por_prioridad = estado == LISTO &&
                                 planificador != NULL &&
                                 planificador->algoritmo_actual == CMN;

    if (ordenar_por_prioridad)
        list_add_sorted(lista, pcb, comparar_prioridad_insercion);
    else
        list_add(lista, pcb);
}

static int quitar_sin_lock(t_estado_proceso estado, uint32_t pid)
{
    t_list *lista = obtener_lista_por_estado(estado);
    if (lista == NULL)
        return -1;

    int cantidad = list_size(lista);
    for (int indice = 0; indice < cantidad; indice++)
    {
        t_PCB *pcb = list_get(lista, indice);
        if (pcb != NULL && pcb->PID == pid)
            return (list_remove(lista, indice) != NULL) ? 0 : -1;
    }

    return -1;
}

static void registrar_transicion_sin_lock(t_PCB *pcb, t_estado_proceso anterior, t_estado_proceso nuevo)
{
    log_info(logger, "## (%d) Pasa del estado %s al estado %s",
             pcb->PID, estado_to_string(anterior), estado_to_string(nuevo));
}

void bloquear_listado_procesos(void)
{
    pthread_mutex_lock(&mutex_listado_procesos);
}

void desbloquear_listado_procesos(void)
{
    pthread_mutex_unlock(&mutex_listado_procesos);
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
    if (pcb == NULL || obtener_lista_por_estado(estado) == NULL)
        return -1;

    pthread_mutex_lock(&mutex_listado_procesos);
    pcb->estado = estado;
    insertar_sin_lock(estado, pcb, false);
    pthread_mutex_unlock(&mutex_listado_procesos);

    if (estado == LISTO)
        lanzar_chequeo_desalojo_cmn(pcb);

    return 0;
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

static int transicionar(t_PCB *pcb, t_estado_proceso nuevo_estado, bool al_frente)
{
    if (pcb == NULL || obtener_lista_por_estado(nuevo_estado) == NULL)
        return -1;

    pthread_mutex_lock(&mutex_listado_procesos);

    t_estado_proceso estado_anterior = pcb->estado;

    if (estado_anterior == nuevo_estado)
    {
        pthread_mutex_unlock(&mutex_listado_procesos);
        return 0;
    }

    if (quitar_sin_lock(estado_anterior, pcb->PID) != 0)
    {
        pthread_mutex_unlock(&mutex_listado_procesos);
        return -1;
    }

    pcb->estado = nuevo_estado;
    insertar_sin_lock(nuevo_estado, pcb, al_frente);
    registrar_transicion_sin_lock(pcb, estado_anterior, nuevo_estado);

    pthread_mutex_unlock(&mutex_listado_procesos);

    if (nuevo_estado == LISTO)
        lanzar_chequeo_desalojo_cmn(pcb);

    return 0;
}

int cambiar_estado(t_PCB *pcb, t_estado_proceso nuevo_estado)
{
    return transicionar(pcb, nuevo_estado, false);
}

int cambiar_estado_al_frente(t_PCB *pcb, t_estado_proceso nuevo_estado)
{
    return transicionar(pcb, nuevo_estado, true);
}

int mover_a_estado(t_PCB *pcb, t_estado_proceso nuevo_estado)
{

    if (pcb == NULL || obtener_lista_por_estado(nuevo_estado) == NULL)
        return -1;

    pthread_mutex_lock(&mutex_listado_procesos);

    t_estado_proceso estado_anterior = pcb->estado;
    pcb->estado = nuevo_estado;
    insertar_sin_lock(nuevo_estado, pcb, false);
    registrar_transicion_sin_lock(pcb, estado_anterior, nuevo_estado);

    pthread_mutex_unlock(&mutex_listado_procesos);

    if (nuevo_estado == LISTO)
        lanzar_chequeo_desalojo_cmn(pcb);

    return 0;
}
