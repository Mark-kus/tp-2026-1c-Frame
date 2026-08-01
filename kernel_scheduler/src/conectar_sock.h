#ifndef CONECTAR_SOCK_H_
#define CONECTAR_SOCK_H_

#include <stdlib.h>
#include <pthread.h>
#include <string.h>
#include <conexiones.h>
#include <commons/log.h>
#include "km_cliente.h"
#include "largo_plazo.h"
#include "mediano_plazo.h"

extern t_log *logger;

/**
 * Descripcion: Hilo de la conexión de pedidos contra Kernel Memory (crear/eliminar
 * segmento, crear/finalizar/suspender/desuspender proceso, etc). Hace el handshake
 * como ROLE_KERNEL_SCHEDULER y, apenas termina, se la entrega a km_cliente_init()
 * para que km_solicitar() pueda usarla. No hace falta que este hilo se quede
 * escuchando: todo el tráfico posterior es request/response vía km_solicitar().
 * @param fd_sock_ptr Puntero a int con el socket ya conectado (se libera adentro).
 * @return NULL siempre (valor de retorno requerido por pthread_create).
 */
void *conectar_sock(void *fd_sock_ptr);

/**
 * Descripcion: Hilo de la segunda conexión contra Kernel Memory, la dedicada a
 * eventos. Hace el handshake como ROLE_KERNEL_SCHEDULER_EVENTOS y se queda
 * escuchando los avisos que KM manda por iniciativa propia (tamaño de memoria,
 * corrupción), reaccionando a cada uno hasta que se corta la conexión.
 * @param fd_sock_ptr Puntero a int con el socket ya conectado (se libera adentro).
 * @return NULL siempre (valor de retorno requerido por pthread_create).
 */
void *escuchar_eventos_memoria(void *fd_sock_ptr);

#endif
