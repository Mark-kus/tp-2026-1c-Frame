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
 * Descripcion: Crea un socket servidor TCP (IPv4) sobre el puerto indicado, le activa
 * SO_REUSEADDR, lo bindea y lo pone en estado de escucha (listen).
 * @param puerto Puerto (como cadena) en el que se debe escuchar.
 * @return File descriptor del socket servidor listo para aceptar clientes, o -1 si ocurrió un error.
 */
int iniciar_servidor(char *puerto);

/**
 * Descripcion: Bloquea esperando y acepta una conexión entrante sobre el socket servidor dado.
 * @param socket_servidor File descriptor del socket servidor en escucha.
 * @return File descriptor del socket del cliente aceptado, o -1 si ocurrió un error.
 */
int esperar_cliente(int socket_servidor);

/**
 * Descripcion: Igual que esperar_cliente, pero además informa por los parámetros de salida
 * la IP y el puerto desde donde se conectó el cliente aceptado.
 * @param socket_servidor File descriptor del socket servidor en escucha.
 * @param ip_cliente Buffer donde se escribe (si no es NULL) la IP del cliente en formato texto (mínimo INET_ADDRSTRLEN bytes).
 * @param puerto_cliente Puntero donde se escribe (si no es NULL) el puerto de origen del cliente, en orden de host.
 * @return File descriptor del socket del cliente aceptado, o -1 si ocurrió un error.
 */
int esperar_cliente_info(int socket_servidor, char *ip_cliente, uint16_t *puerto_cliente);

/**
 * Descripcion: Resuelve la dirección `ip:puerto` y crea una conexión TCP (cliente) hacia ese destino.
 * @param ip Dirección IP o host de destino.
 * @param puerto Puerto de destino (como cadena).
 * @return File descriptor del socket conectado, o -1 si ocurrió un error.
 */
int crear_conexion(char *ip, char *puerto);

/**
 * Descripcion: Envía un handshake genérico (valor fijo 1) al servidor por el socket dado
 * y espera la confirmación de éxito (0) del otro extremo.
 * @param socket_fd File descriptor del socket ya conectado al servidor.
 * @return 0 si el handshake fue exitoso, -1 si hubo error de envío/recepción o el servidor respondió error.
 */
int realizar_handshake_cliente(int socket_fd);

/**
 * Descripcion: Envía el rol del cliente al servidor por el socket dado y espera la confirmación
 * de éxito (0) del otro extremo.
 * @param socket_fd File descriptor del socket ya conectado al servidor.
 * @param rol Código de rol que identifica a este cliente ante el servidor.
 * @return 0 si el handshake fue exitoso, -1 si hubo error de envío/recepción o el servidor respondió error.
 */
int _realizar_handshake_cliente(int socket_fd, role_code rol);

/**
 * Descripcion: Recibe el handshake genérico enviado por un cliente y responde OK (0) si el valor
 * recibido es válido (1), o ERROR (-1) en caso contrario.
 * @param socket_fd File descriptor del socket del cliente ya aceptado.
 * @return 0 si el handshake fue procesado exitosamente, -1 si hubo error o el handshake recibido fue inválido.
 */
int procesar_handshake_servidor(int socket_fd);

/**
 * Descripcion: Recibe el rol enviado por un cliente durante el handshake y responde OK (0)
 * al otro extremo, dejando el rol recibido en el parámetro de salida.
 * @param socket_fd File descriptor del socket del cliente ya aceptado.
 * @param rol_cliente Puntero donde se escribe el rol recibido del cliente.
 * @return 0 si el handshake fue procesado exitosamente, -1 si hubo error de recepción o envío.
 */
int _procesar_handshake_servidor(
    int socket_fd,
    role_code *rol_cliente);

/**
 * Descripcion: Obtiene el valor de la propiedad `key` de un t_config, abortando la ejecución
 * del proceso (con log de error) si dicha propiedad no existe en el archivo de configuración.
 * @param config Configuración (t_config de commons) ya cargada desde donde leer la propiedad.
 * @param key Nombre de la propiedad a buscar.
 * @return Puntero a cadena con el valor de la propiedad (memoria administrada por config).
 */
char *config_get_required(t_config *config, char *key);

#endif