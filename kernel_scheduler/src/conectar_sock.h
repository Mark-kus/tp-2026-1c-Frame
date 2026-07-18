#ifndef CONECTAR_SOCK_H_
#define CONECTAR_SOCK_H_

#include <stdlib.h>
#include <pthread.h>
#include <conexiones.h>
#include <commons/log.h>

extern t_log *logger;

// Conexión única y persistente a Kernel Memory (la que arma conectar_sock).
// Se expone global porque, a diferencia de las CPU o los módulos IO, hay una
// sola: kernel_memory guarda esta conexión en su propia variable global
// (fd_scheduler) para el protocolo Scheduler<->KM completo (crear/eliminar
// segmento, leer/escribir memoria, etc.), así que abrir conexiones nuevas
// ad-hoc por cada syscall pisaría esa referencia del otro lado. Cualquier
// hilo que quiera usarla debe tomar mutex_kernel_memory primero: como es una
// sola conexión de ida y vuelta (mandás un pedido y esperás la respuesta en
// el mismo fd), dos hilos usándola a la vez leerían la respuesta del otro.
//
// TODO (próxima pasada, syscalls de memoria / STDIN-STDOUT reales): definir
// qué pasa si kernel_memory manda algo por su cuenta sobre este mismo fd
// (ej. OP_INFORMAR_CORRUPCION), ya que hoy nadie queda escuchando después
// del handshake — un pedido síncrono podría recibir por error ese push en
// vez de su propia respuesta.
extern int fd_kernel_memory;
extern pthread_mutex_t mutex_kernel_memory;

void *conectar_sock(void *fd_sock_ptr);

#endif
