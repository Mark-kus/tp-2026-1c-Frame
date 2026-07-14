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
#include <structs.h>
#include <arpa/inet.h>

// Logger externo que debe estar definido en cada módulo
extern t_log *logger;

/**
 * Inicia un socket servidor en `puerto` y lo pone en escucha.
 *
 * Returns: fd del servidor o -1 en error.
 */
int iniciar_servidor(char *puerto);

/**
 * Acepta un cliente en `socket_servidor`.
 *
 * Returns: fd del cliente o -1 en error.
 */
int esperar_cliente(int socket_servidor);
int esperar_cliente_info(int socket_servidor, char *ip_cliente, uint16_t *puerto_cliente);

/**
 * Crea una conexión TCP hacia `ip:puerto`.
 *
 * Returns: fd conectado o -1 en error.
 */
int crear_conexion(char *ip, char *puerto);

/**
 * Envía el handshake de cliente y espera la respuesta.
 *
 * Returns: 0 si exitoso, -1 si hubo error.
 */
int realizar_handshake_cliente(int socket_fd);

/**
 * Envía el handshake de cliente y espera la respuesta mandando un rol.
 *
 * Returns: 0 si exitoso, -1 si hubo error.
 */
int _realizar_handshake_cliente(int socket_fd, role_code rol);

/**
 * Procesa un handshake entrante desde un cliente.
 *
 * Returns: 0 si exitoso, -1 si hubo error.
 */
int procesar_handshake_servidor(int socket_fd);

/**
 * Procesa un handshake entrante desde un cliente recibiendo un rol.
 *
 * Returns: 0 si exitoso, -1 si hubo error.
 */
int _procesar_handshake_servidor(
    int socket_fd,
    role_code *rol_cliente);

/**
 * Obtiene la propiedad `key` del config; aborta si no existe.
 *
 * Returns: puntero a cadena con el valor.
 */
char *config_get_required(t_config *config, char *key);

#endif