#ifndef STDIN_H_
#define STDIN_H_

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <structs.h>
#include <commons/log.h>
#include <sys/socket.h>
#include "mensajes.h"

extern t_log *logger;

/**
 * Descripcion: Función que ejecuta el hilo/loop principal de atención de un proceso IO: recibe un paquete del Kernel Scheduler por la conexión indicada y, según el código de operación, deriva la solicitud a atender_stdin, atender_stdout o atender_sleep, liberando el paquete al finalizar.
 * @param arg Puntero a un int con el file descriptor de la conexión con el Kernel Scheduler a atender.
 * @return Siempre retorna NULL (puntero void*), se descarta el valor de retorno.
 */
void *atender_solicitud(void *arg);

/**
 * Descripcion: Libera la memoria asociada a un paquete recibido/enviado (su buffer, el stream del buffer y el propio paquete), sin hacer nada si el puntero recibido es NULL.
 * @param paquete Paquete a destruir, cuyo buffer y stream interno serán liberados.
 * @return No retorna valor (void).
 */
void eliminar_paquete(t_paquete* paquete);

/**
 * Descripcion: Serializa el PID, la cantidad de caracteres leídos y el contenido leído por STDIN en un stream de bytes, y lo envía al Kernel Scheduler como paquete OP_STDIN_RESPONSE, liberando el paquete tras el envío.
 * @param socket Socket de la conexión con el Kernel Scheduler por el cual se enviará la respuesta.
 * @param pid PID del proceso propietario de la solicitud de lectura por STDIN.
 * @param buffer Buffer con los caracteres leídos por teclado a enviar.
 * @param cantidad Cantidad de bytes de buffer a incluir en el mensaje enviado.
 * @return No retorna valor (void).
 */
void enviar_stdin_al_scheduler(int socket, int pid, char* buffer, int cantidad);

/**
 * Descripcion: Atiende una solicitud de IO de tipo STDIN: valida y deserializa la petición recibida, lee por teclado (fgets) la cantidad de caracteres solicitada, arma el buffer final con el texto leído (rellenando o truncando según corresponda) y lo envía al Kernel Scheduler mediante enviar_stdin_al_scheduler.
 * @param fd_conexion Socket de la conexión con el Kernel Scheduler usado para responder la solicitud.
 * @param solicitud_kernel_scheduler Paquete recibido del Kernel Scheduler que contiene el PID y la cantidad de caracteres a leer por STDIN.
 * @return No retorna valor (void).
 */
void atender_stdin(int fd_conexion, t_paquete *solicitud_kernel_scheduler);

typedef struct {
    int32_t pid;
    int32_t cantidad_a_leer;
} t_peticion_stdin;

#endif // STDIN_H_