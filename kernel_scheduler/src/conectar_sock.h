#ifndef CONECTAR_SOCK_H_
#define CONECTAR_SOCK_H_

#include <stdlib.h>
#include <string.h>
#include <conexiones.h>
#include <commons/log.h>
#include "km_cliente.h"
#include "largo_plazo.h"
#include "mediano_plazo.h"

extern t_log *logger;

void *conectar_sock(void *fd_sock_ptr);

/**
 * Hilo de la segunda conexion contra Kernel Memory, la dedicada a eventos.
 * Hace el handshake como ROLE_KERNEL_SCHEDULER_EVENTOS y se queda escuchando los
 * avisos que KM manda por iniciativa propia (tamaño de memoria, corrupcion).
 *
 * @param fd_sock_ptr int* con el socket ya conectado (se libera adentro).
 */
void *escuchar_eventos_memoria(void *fd_sock_ptr);

#endif
