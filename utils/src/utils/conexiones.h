#ifndef CONEXIONES_H_
#define CONEXIONES_H_

#include<stdio.h>
#include<stdlib.h>
#include<sys/socket.h>
#include<unistd.h>
#include<netdb.h>
#include<commons/log.h>
#include<commons/collections/list.h>
#include<string.h>
#include<assert.h>
#include "logger.h"

extern t_log* logger;

int iniciar_servidor(char*);
int esperar_cliente(int);
int crear_conexion(char* ip, char* puerto);
void liberar_conexion(int socket_cliente);

#endif