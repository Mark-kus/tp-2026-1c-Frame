#ifndef ESTADO_PROCESOS_H_
#define ESTADO_PROCESOS_H_

//Commons
#include <commons/log.h>
#include <commons/collections/list.h>

//Librerias de C
#include <pthread.h>

//Funciones propias
#include "corto_plazo.h"
#include "structs.h"

/* =========================
STRUCTS
========================= */

/**
 * Descripción: Contiene las listas de procesos agrupadas por estado.
 */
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

/* =========================
VARIABLES EXTERNAS
========================= */
extern t_log *logger;
extern t_listado_procesos listado_procesos;

/* =========================
FUNCIONES
========================= */

/**
 * Descripcion: Toma a mano el mutex que protege las listas de estado, para poder
 * recorrer una lista completa de forma consistente (p. ej. armar un snapshot).
 * Es el nivel 5 del orden de locks: NO llamar a Kernel Memory ni tomar
 * mutex_listado_cpus mientras se lo tiene.
 * @return No retorna valor (void).
 */
void bloquear_listado_procesos(void);

/**
 * Descripcion: Libera el mutex que protege las listas de estado, tomado
 * previamente con bloquear_listado_procesos().
 * @return No retorna valor (void).
 */
void desbloquear_listado_procesos(void);

/**
 * Descripcion: Igual que cambiar_estado(), pero inserta al FRENTE de la cola destino.
 * Lo usan los desalojos involuntarios (compactación, caída de una CPU): el proceso no
 * consumió su turno, así que vuelve a la cabeza y no al fondo de la cola.
 *
 * Reemplaza al viejo trío "quitar + pcb->estado = X + agregar_al_frente" que hacían a
 * mano tres callers distintos: al no ser atómico, dejaba al PCB publicado en una lista
 * con el campo `estado` apuntando a otra.
 * @param pcb Proceso a mover.
 * @param nuevo_estado Estado destino.
 * @return 0 si la operación fue exitosa, -1 en caso de error.
 */
int cambiar_estado_al_frente(t_PCB *pcb, t_estado_proceso nuevo_estado);

/**
 * Descripcion: Registra en el log la toma de un mutex por parte de un proceso.
 * @param pid PID del proceso que toma el mutex.
 * @param nombre_mutex Nombre identificador del mutex.
 * @return No retorna valor (void).
 */
void log_mutex_tomado(uint32_t pid, const char *nombre_mutex);

/**
 * Descripcion: Registra en el log la liberación de un mutex por parte
 * de un proceso.
 * @param pid PID del proceso que libera el mutex.
 * @param nombre_mutex Nombre identificador del mutex.
 * @return No retorna valor (void).
 */
void log_mutex_liberado(uint32_t pid, const char *nombre_mutex);

/**
 * Descripcion: Inicializa todas las listas de estados del sistema (NUEVO, LISTO,
 * EJECUTANDO, BLOQUEADO, SUSPENDIDO_LISTO, SUSPENDIDO_BLOQUEADO, TERMINADO).
 * Crea únicamente aquellas listas que aún no hayan sido creadas.
 * @return No retorna valor (void).
 */
void listado_procesos_init(void);

/**
 * Descripcion: Agrega un proceso a la lista correspondiente al estado indicado y
 * actualiza pcb->estado. Si el estado es LISTO y el algoritmo activo es CMN, el
 * proceso se inserta respetando el orden de prioridad, y además se lanza el
 * chequeo de desalojo CMN.
 * @param estado Cola de estado destino.
 * @param pcb Proceso a agregar.
 * @return 0 si la operación fue exitosa, -1 en caso de error (pcb nulo o estado inválido).
 */
int agregar_proceso_a_estado(t_estado_proceso estado, t_PCB *pcb);

/*
 * NOTA: quitar_proceso_de_estado_por_pid() ya no es parte de la API.
 *
 * Era la mitad de una transición, y exponerla invitaba a escribir
 * "quitar + pcb->estado = X + agregar", que no es atómico. Si necesitás mover un
 * proceso, usá cambiar_estado() / cambiar_estado_al_frente() / mover_a_estado(): las
 * tres hacen todo bajo un único lock.
 */

/**
 * Descripcion: Cambia el estado de un proceso removiéndolo de la lista
 * de su estado actual e insertándolo (al fondo, u ordenado por prioridad si es
 * LISTO bajo CMN) en la lista del nuevo estado. También actualiza el campo
 * estado del PCB y registra la transición en el log. Si el estado actual es
 * igual al nuevo, no hace nada y devuelve éxito. Si no se pudo quitar el
 * proceso de la lista del estado anterior, no se hace ningún cambio.
 * @param pcb Puntero al proceso cuyo estado se quiere cambiar.
 * @param nuevo_estado Enum del estado destino.
 * @return 0 si el cambio se realizó correctamente, -1 en caso de error.
 */
int cambiar_estado(t_PCB *pcb, t_estado_proceso nuevo_estado);

/**
 * Descripcion: Obtiene la lista asociada a un estado determinado.
 * @param estado Estado cuya lista se desea obtener.
 * @return Puntero a la lista correspondiente o NULL si el estado es inválido.
 */
t_list *obtener_lista_por_estado(t_estado_proceso estado);

/**
 * Descripcion: Remueve y devuelve de forma atómica el primer proceso
 * de la cola LISTO.
 *
 * El proceso queda temporalmente sin pertenecer a ninguna lista hasta que
 * se invoque mover_a_estado() o cambiar_estado().
 * @return PCB seleccionado para ejecución o NULL si la cola LISTO está vacía.
 */
t_PCB *tomar_proximo_listo(void);

/**
 * Descripcion: Inserta un proceso en un nuevo estado asumiendo que ya fue
 * removido previamente de su estado anterior, actualizando pcb->estado y
 * registrando la transición en el log.
 *
 * Esta función se utiliza principalmente cuando el proceso fue extraído
 * de su lista anterior (por ejemplo mediante tomar_proximo_listo())
 * y se desea evitar una segunda remoción.
 * @param pcb Proceso a mover.
 * @param nuevo_estado Estado destino.
 * @return 0 si la operación fue exitosa, -1 en caso de error.
 */
int mover_a_estado(t_PCB *pcb, t_estado_proceso nuevo_estado);

#endif