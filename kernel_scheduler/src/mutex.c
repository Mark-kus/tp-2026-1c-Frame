#include "mutex.h"
#include "estado_procesos.h"
#include <commons/collections/list.h>
#include <commons/collections/queue.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

static t_list *listado_mutex = NULL;
static pthread_mutex_t mutex_registro = PTHREAD_MUTEX_INITIALIZER;

void mutex_registro_init(void)
{
    if (listado_mutex == NULL)
        listado_mutex = list_create();
}

// Busca sin tomar el lock: solo la usan funciones que ya lo tienen tomado.
static t_mutex *buscar_mutex_sin_lock(const char *nombre)
{
    for (int i = 0; i < list_size(listado_mutex); i++)
    {
        t_mutex *mutex = list_get(listado_mutex, i);
        if (strcmp(mutex->nombre, nombre) == 0)
            return mutex;
    }
    return NULL;
}

void mutex_crear(const char *nombre)
{
    pthread_mutex_lock(&mutex_registro);

    if (buscar_mutex_sin_lock(nombre) != NULL)
    {
        pthread_mutex_unlock(&mutex_registro);
        log_warning(logger, "## Mutex %s ya existe, se ignora la creación duplicada", nombre);
        return;
    }

    t_mutex *mutex = malloc(sizeof(t_mutex));
    mutex->nombre = strdup(nombre);
    mutex->estado = 1; // libre
    mutex->duenio_actual = NULL;
    mutex->procesos_bloqueados = queue_create();
    list_add(listado_mutex, mutex);

    pthread_mutex_unlock(&mutex_registro);

    log_info(logger, "## Mutex %s creado", nombre);
}

bool mutex_lock(const char *nombre, t_PCB *pcb)
{
    pthread_mutex_lock(&mutex_registro);

    t_mutex *mutex = buscar_mutex_sin_lock(nombre);
    if (mutex == NULL)
    {
        pthread_mutex_unlock(&mutex_registro);
        log_error(logger, "## (%d) MUTEX_LOCK sobre un mutex inexistente: %s", pcb->PID, nombre);
        return true; // no lo bloqueamos por un mutex que no existe
    }

    if (mutex->estado == 1)
    {
        mutex->estado = 0;
        mutex->duenio_actual = pcb;
        pthread_mutex_unlock(&mutex_registro);
        log_mutex_tomado(pcb->PID, nombre);
        return true;
    }

    // Ocupado: herencia de prioridades si el que espera es mas prioritario
    // que el dueño actual (menor valor numerico = mas prioritario).
    t_PCB *duenio = mutex->duenio_actual;
    if (duenio != NULL && pcb->prioridad_heredada < duenio->prioridad_heredada)
    {
        uint32_t anterior = duenio->prioridad_heredada;
        duenio->prioridad_heredada = pcb->prioridad_heredada;
        log_info(logger, "## %d Cambio de prioridad: %d - %d", duenio->PID, anterior, duenio->prioridad_heredada);
    }

    queue_push(mutex->procesos_bloqueados, pcb);
    pthread_mutex_unlock(&mutex_registro);
    return false;
}

t_PCB *mutex_unlock(const char *nombre, t_PCB *pcb)
{
    pthread_mutex_lock(&mutex_registro);

    t_mutex *mutex = buscar_mutex_sin_lock(nombre);
    if (mutex == NULL)
    {
        pthread_mutex_unlock(&mutex_registro);
        log_error(logger, "## (%d) MUTEX_UNLOCK sobre un mutex inexistente: %s", pcb->PID, nombre);
        return NULL;
    }

    // Restaurar la prioridad original si la habia heredado
    if (pcb->prioridad_heredada != pcb->prioridad_original)
    {
        uint32_t anterior = pcb->prioridad_heredada;
        pcb->prioridad_heredada = pcb->prioridad_original;
        log_info(logger, "## %d Cambio de prioridad: %d - %d", pcb->PID, anterior, pcb->prioridad_heredada);
    }

    t_PCB *siguiente = queue_is_empty(mutex->procesos_bloqueados) ? NULL : queue_pop(mutex->procesos_bloqueados);
    mutex->duenio_actual = siguiente;
    mutex->estado = (siguiente == NULL) ? 1 : 0;

    pthread_mutex_unlock(&mutex_registro);

    log_mutex_liberado(pcb->PID, nombre);
    if (siguiente != NULL)
        log_mutex_tomado(siguiente->PID, nombre);

    return siguiente;
}

t_list *mutex_liberar_todos_de(t_PCB *pcb)
{
    t_list *habilitados = list_create();

    if (pcb == NULL || listado_mutex == NULL)
        return habilitados;

    // A diferencia del resto del archivo, acá se loguea con el registro tomado: diferir
    // los logs obligaría a copiarse los nombres de mutex a una estructura aparte, y la
    // finalización de un proceso es un camino frío (no compite con nada).
    pthread_mutex_lock(&mutex_registro);

    for (int i = 0; i < list_size(listado_mutex); i++)
    {
        t_mutex *mutex = list_get(listado_mutex, i);

        // Caso 1: estaba esperando este mutex. Sale de la cola para que un unlock
        // posterior no se lo entregue a un proceso ya terminado.
        list_remove_element(mutex->procesos_bloqueados->elements, pcb);

        // Caso 2: lo tenía tomado. Se libera y pasa al primero que estuviera esperando.
        if (mutex->duenio_actual != pcb)
            continue;

        t_PCB *siguiente = queue_is_empty(mutex->procesos_bloqueados)
                               ? NULL
                               : queue_pop(mutex->procesos_bloqueados);

        mutex->duenio_actual = siguiente;
        mutex->estado = (siguiente == NULL) ? 1 : 0;

        log_mutex_liberado(pcb->PID, mutex->nombre);

        if (siguiente != NULL)
        {
            log_mutex_tomado(siguiente->PID, mutex->nombre);
            list_add(habilitados, siguiente);
        }
    }

    pthread_mutex_unlock(&mutex_registro);

    return habilitados;
}
