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

// ---------------------------------------------------------------------------
// Helpers internos. TODOS asumen que mutex_listado_procesos YA esta tomado.
//
// Existen para que una transicion completa (sacar de la lista vieja + escribir
// pcb->estado + insertar en la lista nueva) ocurra bajo UN solo lock. Antes cada paso
// tomaba y soltaba el mutex por su cuenta, y `pcb->estado` se escribia recien al final,
// afuera: entre que el PCB se publicaba en la cola nueva y que su campo `estado` se
// actualizaba, el planificador podia sacarlo y despacharlo, y despues la escritura
// atrasada le pisaba el estado. El proceso quedaba EJECUTANDO en una CPU con el campo
// diciendo LISTO, y el siguiente quitar_de_estado() ya no lo encontraba nunca mas.
// ---------------------------------------------------------------------------

// Bajo CMN, LISTO se mantiene ordenada por prioridad_heredada (a menor valor, mayor
// prioridad) para que tomar_proximo_listo() siempre saque al proceso mas prioritario.
// EJECUTANDO no se ordena: el orden ahi no tiene sentido, un proceso ejecutando ya esta
// asignado a su CPU independientemente de su posicion en la lista.
static void insertar_sin_lock(t_estado_proceso estado, t_PCB *pcb, bool al_frente)
{
    t_list *lista = obtener_lista_por_estado(estado);

    // Los desalojos involuntarios (compactacion, caida de una CPU) van al frente: el
    // proceso no llego a consumir su turno, asi que no le toca volver al fondo.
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

// El log va DENTRO del lock a proposito: si se emitiera afuera, dos transiciones
// concurrentes podrian loguearse en orden inverso al que realmente ocurrieron, y el log
// es la evidencia con la que se corrige el TP.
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
    if (pcb == NULL || obtener_lista_por_estado(estado) == NULL)
        return -1;

    pthread_mutex_lock(&mutex_listado_procesos);
    pcb->estado = estado;
    insertar_sin_lock(estado, pcb, false);
    pthread_mutex_unlock(&mutex_listado_procesos);

    // Cada vez que un proceso entra a LISTO puede ser candidato a desalojar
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


// Implementacion comun de cambiar_estado() y cambiar_estado_al_frente(): saca al proceso
// de su cola actual, le actualiza el estado y lo mete en la nueva, todo bajo un unico
// lock. Que sea una sola seccion critica es justamente lo que arregla la carrera: no
// existe ningun instante en que el PCB este publicado en una lista con el campo `estado`
// apuntando a otra.
static int transicionar(t_PCB *pcb, t_estado_proceso nuevo_estado, bool al_frente)
{
    if (pcb == NULL || obtener_lista_por_estado(nuevo_estado) == NULL)
        return -1;

    pthread_mutex_lock(&mutex_listado_procesos);

    t_estado_proceso estado_anterior = pcb->estado;

    // Ya está en el estado destino: puede pasar cuando el desalojo (RR/CMN/
    // compactación) ya lo movió "optimistamente" antes de que llegue la
    // confirmación asíncrona de la CPU, que también llama a cambiar_estado().
    // Sin este corte, la segunda llamada re-insertaría el proceso al final
    // de la lista (o reordenado), pisando una inserción especial al frente.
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

    // Fuera del lock: lanza un hilo y no debe correr con el mutex tomado.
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
    // El caller ya lo saco de su lista (tipicamente con tomar_proximo_listo()), asi que
    // aca solo se publica en la nueva. Igual que en transicionar(), el campo `estado` y
    // la insercion van bajo el mismo lock.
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