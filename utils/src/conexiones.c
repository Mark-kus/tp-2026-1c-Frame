#include "conexiones.h"
#include <stdint.h>

int iniciar_servidor(char *puerto)
{
	int socket_servidor;

	struct addrinfo hints, *servinfo;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;

	getaddrinfo(NULL, puerto, &hints, &servinfo);

	// Creamos el socket de escucha del servidor
	socket_servidor = socket(servinfo->ai_family,
							 servinfo->ai_socktype,
							 servinfo->ai_protocol);
	// Asociamos el socket a un puerto
	bind(socket_servidor, servinfo->ai_addr, servinfo->ai_addrlen);
	// Escuchamos las conexiones entrantes
	listen(socket_servidor, SOMAXCONN);
	freeaddrinfo(servinfo);
	log_trace(logger, "Listo para escuchar a mi cliente");

	return socket_servidor;
}

int esperar_cliente(int socket_servidor)
{
	// Aceptamos un nuevo cliente
	int socket_cliente = accept(socket_servidor, NULL, NULL);
	log_info(logger, "Se conecto un cliente!");

	return socket_cliente;
}

t_config *iniciar_config(void)
{
	t_config *nuevo_config;

	nuevo_config = config_create("cliente.config");

	return nuevo_config;
}

int crear_conexion(char *ip, char *puerto)
{
	struct addrinfo hints;
	struct addrinfo *server_info;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;

	getaddrinfo(ip, puerto, &hints, &server_info);

	// Ahora vamos a crear el socket.
	int socket_cliente = socket(server_info->ai_family,
								server_info->ai_socktype,
								server_info->ai_protocol);

	// Ahora que tenemos el socket, vamos a conectarlo
	connect(socket_cliente, server_info->ai_addr, server_info->ai_addrlen);

	freeaddrinfo(server_info);

	return socket_cliente;
}

void liberar_conexion(int socket_cliente)
{
	close(socket_cliente);
}

void realizar_handshake_cliente(int socket_fd)
{
	size_t bytes;
	int32_t handshake = 1;
	int32_t result;

	bytes = send(socket_fd, &handshake, sizeof(int32_t), 0);
	if (bytes <= 0)
	{
		log_error(logger, "Error al enviar handshake al servidor");
		return;
	}

	bytes = recv(socket_fd, &result, sizeof(int32_t), MSG_WAITALL);
	if (bytes <= 0)
	{
		log_error(logger, "Error al recibir respuesta de handshake del servidor (broken pipe)");
		return;
	}

	if (result == 0)
	{
		log_info(logger, "Handshake exitoso con servidor");
	}
	else
	{
		log_error(logger, "Error en el handshake con servidor");
	}
}

void procesar_handshake_servidor(int socket_fd)
{
	size_t bytes;
	int32_t handshake;
	int32_t resultOk = 0;
	int32_t resultError = -1;

	bytes = recv(socket_fd, &handshake, sizeof(int32_t), MSG_WAITALL);
	if (bytes <= 0)
	{
		log_error(logger, "Error al recibir handshake del cliente");
		close(socket_fd);
		return;
	}

	if (handshake == 1)
	{
		bytes = send(socket_fd, &resultOk, sizeof(int32_t), 0);
		if (bytes <= 0)
		{
			log_error(logger, "Error al enviar resultado OK del handshake");
		}
		else
		{
			log_info(logger, "Handshake exitoso con cliente");
		}
	}
	else
	{
		bytes = send(socket_fd, &resultError, sizeof(int32_t), 0);
		log_error(logger, "Error: handshake inválido recibido del cliente");
	}

	close(socket_fd);
}

char *config_get_required(t_config *config, const char *key)
{
	if (!config_has_property(config, key))
	{
		log_error(logger, "No se encontro la propiedad %s en el archivo config", key);
		abort();
	}
	return config_get_string_value(config, key);
}