#ifndef ATENDER_SWAP_H_
#define ATENDER_SWAP_H_



//manejo hilo para conexión con swap
//recibo op_code, registro fd y tamaños y termino
//swap es pasivo, no va a enviar mensajes de repente después de OP_SWAP_INFO

void *atender_swap(void *fd_conexion_ptr);

#endif