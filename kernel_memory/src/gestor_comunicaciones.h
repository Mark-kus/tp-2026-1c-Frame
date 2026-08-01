#ifndef GESTOR_COMUNICACIONES_H_
#define GESTOR_COMUNICACIONES_H_

#include <pthread.h>
#include <commons/collections/list.h>

extern int fd_scheduler;

/**
 * Descripcion: Inicializa el mutex que protege el acceso concurrente a la variable global fd_scheduler.
 * @return No retorna valor (void).
 */
void inicializar_semaforos();

/**
 * Descripcion: Toma (lockea) el mutex de fd_scheduler antes de leer o modificar esa variable global.
 * @return No retorna valor (void).
 */
void wait_fd_scheduler();

/**
 * Descripcion: Libera (unlockea) el mutex de fd_scheduler luego de leer o modificar esa variable global.
 * @return No retorna valor (void).
 */
void signal_fd_scheduler();

#endif