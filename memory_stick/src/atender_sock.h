#ifndef ATENDER_SOCK_H_
#define ATENDER_SOCK_H_

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>
#include <commons/log.h>
#include <conexiones.h>
#include <mensajes.h>
#include "memoria.h"

extern t_log *logger;

typedef struct
{
    int fd;
    t_memoria_stick *memoria;
    // Las CPUs se conectan de cero y hay que hacerles el handshake; la conexion con
    // Kernel Memory ya lo hizo en main(), asi que volver a leer un rol de ahi se comeria
    // el primer pedido real (OP_MEMORY_READ) creyendo que es un role_code.
    bool requiere_handshake;
} t_atender_args;

/**
 * Descripcion: Le informa a Kernel Memory el tamaño de este stick y el puerto en el que escucha a las
 * CPUs enviando un paquete OP_AGREGAR_STICK con payload [uint32 tamanio][uint32 puerto_escucha], y espera
 * la respuesta OP_OK de confirmacion.
 * @param fd_kernel_memory Descriptor de la conexion ya establecida con Kernel Memory.
 * @param tamanio_memoria Tamaño en bytes de la memoria simulada de este stick.
 * @param puerto_escucha Puerto en el que este stick escucha las conexiones entrantes de las CPUs.
 * @return 0 si Kernel Memory confirmo con OP_OK, -1 si hubo un error de envio, de conexion o si la respuesta no fue OP_OK.
 */
int notificar_tamanio_a_kernel_memory(int fd_kernel_memory, uint32_t tamanio_memoria, uint32_t puerto_escucha);

/**
 * Descripcion: Funcion de hilo que atiende una conexion entrante (de una CPU o de Kernel Memory). Si
 * corresponde, realiza el handshake de servidor para validar el rol del cliente (solo se acepta ROLE_CPU);
 * luego delega en atender_tarea el procesamiento de los pedidos hasta que la conexion se cierra.
 * @param args_ptr Puntero a un t_atender_args (casteado desde void*) con el fd, la memoria del stick y si requiere handshake; se libera dentro de la funcion.
 * @return NULL siempre, una vez finalizada la atencion de la conexion (requerido por la firma de pthread).
 */
void *atender_sock(void *args_ptr);

/**
 * Descripcion: Recibe paquetes por el socket en un bucle y despacha cada uno segun su codigo de operacion
 * (OP_IDENTIFICAR_CPU, OP_MEMORY_WRITE, OP_MEMORY_READ), respondiendo al cliente correspondiente. El bucle
 * termina cuando no se puede recibir mas un paquete o cuando el procesamiento de uno falla o indica cierre.
 * @param fd Descriptor de la conexion desde la cual se reciben los pedidos.
 * @param memoria Estructura de memoria simulada del stick sobre la que se realizan las lecturas/escrituras.
 * @return No retorna valor (void).
 */
void atender_tarea(int fd, t_memoria_stick *memoria);

#endif
