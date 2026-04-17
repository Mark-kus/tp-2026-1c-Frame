#ifndef SERVER_H_
#define SERVER_H_

#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>
#include <netdb.h>
#include <commons/log.h>
#include <commons/collections/list.h>
#include <string.h>
#include <assert.h>

typedef enum
{
	MENSAJE,
	PAQUETE
}op_code;

//le aclaro que el logger es externo para que no me tire error 
//de variable no declarada en mensajes.c, la idea es que si se
// llama a esta funcion debe haber un logger creado 
extern t_log* logger; 

void* recibir_buffer(int*, int);
int recibir_operacion(int socket_cliente);
void recibir_mensaje(int socket_cliente);
t_list* recibir_paquete(int socket_cliente);

#endif