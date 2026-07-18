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

/** Despierta al planificador. Llamar SIEMPRE despues de soltar otros locks. */
void notificar_planificador(void);

/** Bloquea hasta que haya trabajo para despachar. */
void esperar_trabajo(void);

// --- Pausa de planificacion (compactacion / BSOD) -------------------------

void pausar_planificacion(void);
void reanudar_planificacion(void);

/**
 * Se consulta DENTRO de la seccion critica de listado_cpus, para que no exista
 * ventana entre marcar la pausa y elegir CPU.
 */
bool esta_pausado(void);

// --- Espera de desalojos (compactacion) -----------------------------------

/** Fija cuantas CPUs se mandaron a desalojar antes de esperarlas. */
void fijar_desalojos_pendientes(int cantidad);

/** Bloquea hasta que todas las CPUs marcadas hayan confirmado el desalojo. */
void esperar_desalojos(void);

/** Una CPU confirmo su desalojo. Llamar ANTES de cualquier pedido a Kernel Memory. */
void notificar_desalojo_completado(void);

#endif
