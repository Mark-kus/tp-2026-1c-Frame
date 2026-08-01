#ifndef ATENDER_SWAP_H_
#define ATENDER_SWAP_H_



//manejo hilo para conexión con swap
//recibo op_code, registro fd y tamaños y termino
//swap es pasivo, no va a enviar mensajes de repente después de OP_SWAP_INFO

/**
 * Descripcion: Hilo atendido por Kernel Memory para la conexión con Swap. Espera un único
 * paquete OP_SWAP_INFO con el tamaño total y el tamaño de bloque de swap, registra esos
 * datos junto con el fd (gestor_swap_registrar) y termina; Swap es pasivo y no manda más
 * mensajes por su cuenta, así que el hilo no queda en loop de lectura.
 * @param fd_conexion_ptr Puntero a un int con el file descriptor del socket de Swap (se libera con free dentro de la función).
 * @return NULL siempre, ya sea porque Swap se desconectó antes de informar sus tamaños, envió una operación inesperada, o porque el registro se completó con éxito.
 */
void *atender_swap(void *fd_conexion_ptr);

#endif