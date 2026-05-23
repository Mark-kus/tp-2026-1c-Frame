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
#include <structs.h>

// Logger externo que debe estar definido en cada módulo
extern t_log *logger;

int recibir_operacion(int socket_cliente);
void *recibir_buffer(uint32_t *, int);
t_paquete* crear_paquete(op_code codigo_operacion);
t_paquete* recibir_paquete_socket(int socket);
int enviar_paquete(int socket, t_paquete* paquete);
void eliminar_paquete(t_paquete* paquete);


#endif