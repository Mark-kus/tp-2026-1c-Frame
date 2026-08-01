#ifndef MEDIANO_PLAZO_H_
#define MEDIANO_PLAZO_H_

#include <pthread.h>
#include <unistd.h>
#include <commons/config.h>
#include "estado_procesos.h"
#include "structs.h"
#include <commons/collections/list.h>
#include <stdbool.h>

extern t_log *logger;

/**
 * Descripcion: Inicializa la configuración de suspensión de mediano plazo,
 * leyendo SUSPENSION_TIMEOUT del archivo de configuración y creando la lista
 * de timers si no existía.
 * @param config Configuración del sistema, de donde se lee SUSPENSION_TIMEOUT.
 * @return No retorna valor (void).
 */
void mediano_plazo_init(t_config *config);

/**
 * Descripcion: Crea un timer de suspensión para el PCB, lo registra por PID en
 * la lista de timers y lanza el hilo que, al vencer SUSPENSION_TIMEOUT, suspende
 * al proceso (lo manda a SWAP vía Kernel Memory) si sigue bloqueado.
 * @param pcb Proceso para el que se crea el timer.
 * @return No retorna valor (void).
 */
void crear_timer_suspension(t_PCB *pcb);

/**
 * Descripcion: Elimina el timer de suspensión asociado al PCB, si existe, para
 * que no dispare la suspensión de un proceso que ya no está bloqueado.
 * @param pcb Proceso cuyo timer se elimina.
 * @return No retorna valor (void).
 */
void eliminar_timer_suspension(t_PCB *pcb);

/**
 * Descripcion: Registra que un proceso pasó a estado BLOQUEADO (cambiando su
 * estado) y le crea el timer de suspensión correspondiente.
 * @param pcb Proceso que se bloquea.
 * @return No retorna valor (void).
 */
void bloquear_proceso(t_PCB *pcb);

/**
 * Descripcion: Registra que un proceso terminó su bloqueo. Si estaba
 * SUSPENDIDO_BLOQUEADO lo pasa a SUSPENDIDO_LISTO e intenta desuspender
 * procesos; si su IO terminó mientras había una suspensión en curso, deja que
 * esa suspensión termine el trabajo (queda en SUSP. READY); en otro caso lo
 * pasa a LISTO y notifica al planificador.
 * @param pcb Proceso que sale de BLOQUEADO.
 * @return No retorna valor (void).
 */
void desbloquear_proceso(t_PCB *pcb);

/**
 * Descripcion: Si el proceso está suspendido, lo trae de SWAP y lo deja en BLOCK: sigue bloqueado por
 * su IO, pero ya con sus segmentos en memoria principal. Devuelve true si quedó residente.
 *
 * Lo necesita el camino de STDIN. El resultado de la IO hay que escribirlo en la memoria
 * del proceso, y si se lo suspendió mientras esperaba el input del usuario sus segmentos
 * están en SWAP: la escritura fallaba con "fuera de segmento" y el texto ingresado se
 * perdía en silencio. Pasaba en TODA lectura que tardara más que SUSPENSION_TIMEOUT, o
 * sea siempre que hay una persona tipeando.
 *
 * Traerlo acá y no después de desbloquearlo también evita la carrera opuesta: si primero
 * lo pasáramos a READY, una CPU libre podría tomarlo y leer la posición antes de que se
 * haya escrito.
 *
 * La transición SUSP. BLOCK -> BLOCK es el "activate" del modelo de 7 estados: el proceso
 * recupera memoria pero sigue esperando el evento que lo bloqueó.
 * @param pcb Proceso a traer a memoria si está suspendido.
 * @return true si el proceso quedó residente en memoria (o ya lo estaba), false si Kernel Memory no pudo desuspenderlo.
 */
bool traer_a_memoria_para_io(t_PCB *pcb);

/**
 * Descripcion: Se llama cada vez que se libera memoria (terminó un proceso, se conectó un stick,
 * terminó una compactación): recorre los suspendidos en SUSPENDIDO_LISTO ordenados
 * por prioridad y pasa a LISTO los que entren en memoria sin compactar.
 * @return No retorna valor (void).
 */
void intentar_desuspender_procesos(void);

#endif
