#ifndef CONEXIONES_H_
#define CONEXIONES_H_

#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>
#include <netdb.h>
#include <commons/log.h>
#include <commons/config.h>
#include <string.h>
#include <assert.h>

// Logger externo que debe estar definido en cada módulo
extern t_log *logger;

t_config *iniciar_config(void);
int iniciar_servidor(char *);
int esperar_cliente(int);
int crear_conexion(char *ip, char *puerto);
void liberar_conexion(int socket_cliente);
void realizar_handshake_cliente(int socket_fd);
// Retorna 0 en handshake exitoso (no cierra socket) y -1 en error (cierra socket).
int procesar_handshake_servidor(int socket_fd);
char *config_get_required(t_config *config, char *key);

#endif