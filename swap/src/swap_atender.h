#ifndef SWAP_ATENDER_H_
#define SWAP_ATENDER_H_

#include <structs.h>
#include <mensajes.h>
#include "swap_file.h"

/**
 * Descripcion: Arma un paquete con el tamaño total y el tamaño de bloque del swap y lo envía
 * a Kernel Memory mediante la operación OP_SWAP_INFO.
 * @param socket_kernel Socket conectado a Kernel Memory al cual se envía la información.
 * @param swap Estructura del swap de la cual se obtienen el tamaño total y el tamaño de bloque.
 * @return No retorna valor (void).
 */
void swap_informar_tamanios(int socket_kernel, t_swap_file *swap);

/**
 * Descripcion: Escucha en loop los paquetes que envía Kernel Memory por el socket y despacha
 * cada pedido de lectura o escritura de bloque al handler correspondiente, hasta que Kernel Memory se desconecte.
 * @param socket_kernel Socket conectado a Kernel Memory desde el cual se reciben los pedidos.
 * @param swap Estructura del swap sobre la que se ejecutan las operaciones de lectura/escritura de bloques.
 * @return No retorna valor (void).
 */
void swap_atender_kernel(int socket_kernel, t_swap_file *swap);

#endif
