#ifndef PAUSA_H_
#define PAUSA_H_

#include <stdbool.h>

/**
 * Primitivas de sincronizacion del planificador de corto plazo.
 *
 * Cumplen dos funciones:
 *   1. Reemplazar el busy-wait del loop de despacho por una espera con condvar.
 *   2. Dar el mecanismo de pausa que necesita la compactacion, que exige que no
 *      se despache nada hasta que Kernel Memory confirme.
 *
 * Todos los mutex de este modulo son HOJA en el orden de locks: se toman solos,
 * nunca teniendo tomado otro mutex del sistema.
 */

// --- Trabajo disponible ---------------------------------------------------

/**
 * Descripcion: Marca que hay trabajo disponible y despierta al planificador
 * (loop_planificador) si estaba esperando. Llamar SIEMPRE despues de soltar
 * otros locks.
 * @return No retorna valor (void).
 */
void notificar_planificador(void);

/**
 * Descripcion: Bloquea al caller hasta que haya trabajo para despachar
 * (notificado con notificar_planificador()), y consume el aviso.
 * @return No retorna valor (void).
 */
void esperar_trabajo(void);

// --- Pausa de planificacion (compactacion / BSOD) -------------------------

/**
 * Descripcion: Marca la planificación como pausada, para que el planificador
 * no despache nuevos procesos a CPU mientras dure la compactación o el BSOD.
 * @return No retorna valor (void).
 */
void pausar_planificacion(void);

/**
 * Descripcion: Marca la planificación como no pausada, despierta a quien
 * esperaba esta_pausado() y notifica al planificador para que retome el despacho.
 * @return No retorna valor (void).
 */
void reanudar_planificacion(void);

/**
 * Descripcion: Indica si la planificación está actualmente pausada. Se
 * consulta DENTRO de la seccion critica de listado_cpus, para que no exista
 * ventana entre marcar la pausa y elegir CPU.
 * @return true si la planificación está pausada, false en caso contrario.
 */
bool esta_pausado(void);

// --- Espera de desalojos (compactacion) -----------------------------------

/**
 * Descripcion: Fija cuantas CPUs se mandaron a desalojar antes de esperarlas
 * con esperar_desalojos().
 * @param cantidad Cantidad de CPUs con desalojo pendiente a esperar.
 * @return No retorna valor (void).
 */
void fijar_desalojos_pendientes(int cantidad);

/**
 * Descripcion: Bloquea al caller hasta que todas las CPUs marcadas con
 * fijar_desalojos_pendientes() hayan confirmado el desalojo.
 * @return No retorna valor (void).
 */
void esperar_desalojos(void);

/**
 * Descripcion: Registra que una CPU confirmo su desalojo, decrementando el
 * contador de desalojos pendientes y despertando a esperar_desalojos() cuando
 * llega a cero. Llamar ANTES de cualquier pedido a Kernel Memory.
 * @return No retorna valor (void).
 */
void notificar_desalojo_completado(void);

#endif
