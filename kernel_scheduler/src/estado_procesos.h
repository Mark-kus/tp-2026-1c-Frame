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
 * Descripción: Toma / libera a mano el mutex que protege las listas de estado, para
 * poder recorrer una lista completa de forma consistente (p. ej. armar un snapshot).
 * Es el nivel 5 del orden de locks: NO llamar a Kernel Memory ni tomar
 * mutex_listado_cpus mientras se lo tiene.
 *
 * @return void
 */
void bloquear_listado_procesos(void);
void desbloquear_listado_procesos(void);

/**
 * Descripción: Inserta un proceso al FRENTE de la cola de un estado, en vez de al final.
 * Lo usan los desalojos involuntarios (compactación, caída de una CPU): el proceso no
 * consumió su turno, así que vuelve a la cabeza y no al fondo de la cola.
 *
 * @param estado Cola de estado destino.
 * @param pcb Proceso a agregar.
 * @return 0 si la operación fue exitosa, -1 en caso de error.
 */
int agregar_proceso_a_estado_al_frente(t_estado_proceso estado, t_PCB *pcb);

/**
 * Descripción: Registra en el log la toma de un mutex por parte de un proceso.
 *
 * @param pid PID del proceso que toma el mutex.
 * @param nombre_mutex Nombre identificador del mutex.
 * @return void
 */
void log_mutex_tomado(uint32_t pid, const char *nombre_mutex);

/**
 * Descripción: Registra en el log la liberación de un mutex por parte
 * de un proceso.
 *
 * @param pid PID del proceso que libera el mutex.
 * @param nombre_mutex Nombre identificador del mutex.
 * @return void
 */
void log_mutex_liberado(uint32_t pid, const char *nombre_mutex);

/**
 * Descripción: Inicializa todas las listas de estados del sistema.
 * Crea únicamente aquellas listas que aún no hayan sido creadas.
 *
 * @return void
 */
void listado_procesos_init(void);

/**
 * Descripción: Agrega un proceso a la lista correspondiente al estado indicado.
 * Si el estado es LISTO y el algoritmo activo es CMN, el proceso se inserta
 * respetando el orden de prioridad.
 *
 * @param estado Cola de estado destino.
 * @param pcb Proceso a agregar.
 * @return 0 si la operación fue exitosa, -1 en caso de error.
 */
int agregar_proceso_a_estado(t_estado_proceso estado, t_PCB *pcb);

/**
 * Descripción: Busca y elimina un proceso de la lista correspondiente
 * al estado indicado utilizando su PID.
 *
 * @param estado Estado donde se buscará el proceso.
 * @param pid PID del proceso a remover.
 * @return 0 si el proceso fue removido correctamente, -1 en caso de error.
 */
int quitar_proceso_de_estado_por_pid(t_estado_proceso estado, uint32_t pid);

/**
 * Descripción: Cambia el estado de un proceso removiéndolo de la lista
 * de su estado actual e insertándolo en la lista del nuevo estado.
 * También actualiza el campo estado del PCB y registra la transición.
 *
 * Si no se pudo quitar el proceso de la lista del estado anterior, no se hace ningún cambio.
 * Si no se pudo agregar el proceso a la lista del nuevo estado, se vuelve a agregar el proceso a la lista del estado anterior.
 * @param pcb  puntero al proceso cuyo estado se quiere cambiar.
 * @param nuevo_estado Enum del estado destino.
 * @return 0 si el cambio se realizó correctamente, -1 en caso de error.
 */
int cambiar_estado(t_PCB *pcb, t_estado_proceso nuevo_estado);

/**
 * Descripción: Obtiene la lista asociada a un estado determinado.
 *
 * @param estado Estado cuya lista se desea obtener.
 * @return Puntero a la lista correspondiente o NULL si el estado es inválido.
 */
t_list *obtener_lista_por_estado(t_estado_proceso estado);

/**
 * Descripción: Remueve y devuelve de forma atómica el primer proceso
 * de la cola LISTO.
 *
 * El proceso queda temporalmente sin pertenecer a ninguna lista hasta que
 * se invoque mover_a_estado() o cambiar_estado().
 *
 * @return PCB seleccionado para ejecución o NULL si la cola LISTO está vacía.
 */
t_PCB *tomar_proximo_listo(void);

/**
 * Descripción: Inserta un proceso en un nuevo estado asumiendo que ya fue
 * removido previamente de su estado anterior.
 *
 * Esta función se utiliza principalmente cuando el proceso fue extraído
 * de su lista anterior (por ejemplo mediante tomar_proximo_listo())
 * y se desea evitar una segunda remoción.
 *
 * @param pcb Proceso a mover.
 * @param nuevo_estado Estado destino.
 * @return 0 si la operación fue exitosa, -1 en caso de error.
 */
int mover_a_estado(t_PCB *pcb, t_estado_proceso nuevo_estado);

/**
 * Descripción: Igual que cambiar_estado(), pero insertando al PRINCIPIO de
 * la lista del estado destino en vez de al final. Uso excepcional: procesos
 * desalojados por compactación de memoria (ver enunciado).
 *
 * @param pcb Proceso cuyo estado se quiere cambiar.
 * @param nuevo_estado Enum del estado destino.
 * @return 0 si el cambio se realizó correctamente, -1 en caso de error.
 */
int cambiar_estado_al_frente(t_PCB *pcb, t_estado_proceso nuevo_estado);

#endif