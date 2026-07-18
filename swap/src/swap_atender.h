#ifndef SWAP_ATENDER_H_
#define SWAP_ATENDER_H_

#include <structs.h>
#include <mensajes.h>
#include "swap_file.h"

// Informo a KM bloque y total
void swap_informar_tamanios(int socket_kernel, t_swap_file *swap);

// En loop hasta que se desconecte
void swap_atender_kernel(int socket_kernel, t_swap_file *swap);

#endif
