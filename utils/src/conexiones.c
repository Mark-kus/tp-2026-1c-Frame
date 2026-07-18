#include "conexiones.h"
#include <stdint.h>
#include <sys/types.h>

int iniciar_servidor(char *puerto)
{
	int socket_servidor;

	struct addrinfo hints, *servinfo;
	int resultado_getaddrinfo;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;

	resultado_getaddrinfo = getaddrinfo(NULL, puerto, &hints, &servinfo);
	if (resultado_getaddrinfo != 0)
	{
		log_error(logger, "Error al obtener informacion de direccion: %s", gai_strerror(resultado_getaddrinfo));
		return -1;
	}

	// Creamos el socket de escucha del servidor
	socket_servidor = socket(servinfo->ai_family,
							 servinfo->ai_socktype,
							 servinfo->ai_protocol);
	if (socket_servidor == -1)
	{
		log_error(logger, "Error al crear socket de servidor");
		freeaddrinfo(servinfo);
		return -1;
	}
	// Sin esto, al reiniciar un modulo el puerto queda en TIME_WAIT y el bind falla
	// con "Address already in use" durante ~1 minuto.
	int reutilizar = 1;
	if (setsockopt(socket_servidor, SOL_SOCKET, SO_REUSEADDR, &reutilizar, sizeof(reutilizar)) == -1)
	{
		log_warning(logger, "No se pudo activar SO_REUSEADDR; el puerto puede tardar en liberarse");
	}

	// Asociamos el socket a un puerto
	if (bind(socket_servidor, servinfo->ai_addr, servinfo->ai_addrlen) == -1)
	{
		log_error(logger, "Error al asociar socket de servidor al puerto");
		close(socket_servidor);
		freeaddrinfo(servinfo);
		return -1;
	}
	// Escuchamos las conexiones entrantes
	if (listen(socket_servidor, SOMAXCONN) == -1)
	{
		log_error(logger, "Error al poner el socket de servidor en escucha");
		close(socket_servidor);
		freeaddrinfo(servinfo);
		return -1;
	}
	freeaddrinfo(servinfo);
	log_trace(logger, "Listo para escuchar a mi cliente");

	return socket_servidor;
}

int esperar_cliente(int socket_servidor)
{
	// Aceptamos un nuevo cliente
	int socket_cliente = accept(socket_servidor, NULL, NULL);
	if (socket_cliente == -1)
	{
		log_error(logger, "Error al aceptar un cliente");
		return -1;
	}

	log_info(logger, "Se conecto un cliente!");

	return socket_cliente;
}

int esperar_cliente_info(int socket_servidor, char *ip_cliente, uint16_t *puerto_cliente)
{
	struct sockaddr_in direccion_cliente;
	socklen_t tamanio = sizeof(direccion_cliente);

	int socket_cliente = accept(
		socket_servidor,
		(struct sockaddr *)&direccion_cliente,
		&tamanio);

	if (socket_cliente == -1)
	{
		log_error(logger, "Error al aceptar un cliente");
		return -1;
	}

	if (ip_cliente != NULL)
	{
		inet_ntop(AF_INET,
				  &direccion_cliente.sin_addr,
				  ip_cliente,
				  INET_ADDRSTRLEN);
	}

	if (puerto_cliente != NULL)
	{
		*puerto_cliente = ntohs(direccion_cliente.sin_port);
	}

	log_info(logger, "Se conectó un cliente");

	return socket_cliente;
}

int crear_conexion(char *ip, char *puerto)
{
	struct addrinfo hints;
	struct addrinfo *server_info;
	int resultado_getaddrinfo;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;

	resultado_getaddrinfo = getaddrinfo(ip, puerto, &hints, &server_info);
	if (resultado_getaddrinfo != 0)
	{
		log_error(logger, "Error al obtener informacion de direccion: %s", gai_strerror(resultado_getaddrinfo));
		return -1;
	}

	// Ahora vamos a crear el socket.
	int socket_cliente = socket(server_info->ai_family,
								server_info->ai_socktype,
								server_info->ai_protocol);
	if (socket_cliente == -1)
	{
		log_error(logger, "Error al crear socket cliente");
		freeaddrinfo(server_info);
		return -1;
	}

	// Ahora que tenemos el socket, vamos a conectarlo
	if (connect(socket_cliente, server_info->ai_addr, server_info->ai_addrlen) == -1)
	{
		log_error(logger, "Error al conectar socket cliente");
		close(socket_cliente);
		freeaddrinfo(server_info);
		return -1;
	}

	freeaddrinfo(server_info);

	return socket_cliente;
}

int realizar_handshake_cliente(int socket_fd)
{
	ssize_t bytes;
	int32_t handshake = 1;
	int32_t result;

	bytes = send(socket_fd, &handshake, sizeof(int32_t), 0);
	if (bytes <= 0)
	{
		log_error(logger, "Error al enviar handshake al servidor");
		return -1;
	}

	bytes = recv(socket_fd, &result, sizeof(int32_t), MSG_WAITALL);
	if (bytes <= 0)
	{
		log_error(logger, "Error al recibir respuesta de handshake del servidor (broken pipe)");
		return -1;
	}

	if (result == 0)
	{
		log_info(logger, "Handshake exitoso con servidor");
		return 0;
	}

	log_error(logger, "Error en el handshake con servidor");
	return -1;
}

int _realizar_handshake_cliente(int socket_fd, role_code rol)
{
	ssize_t bytes;
	int32_t result;

	bytes = send(socket_fd, &rol, sizeof(role_code), 0);
	if (bytes <= 0)
	{
		log_error(logger, "Error al enviar handshake al servidor");
		return -1;
	}

	bytes = recv(socket_fd, &result, sizeof(int32_t), MSG_WAITALL);
	if (bytes <= 0)
	{
		log_error(logger, "Error al recibir respuesta de handshake del servidor (broken pipe)");
		return -1;
	}

	if (result == 0)
	{
		log_info(logger, "Handshake exitoso con servidor");
		return 0;
	}

	log_error(logger, "Error en el handshake con servidor");
	return -1;
}

int procesar_handshake_servidor(int socket_fd)
{
	ssize_t bytes;
	int32_t handshake;
	int32_t resultOk = 0;
	int32_t resultError = -1;

	bytes = recv(socket_fd, &handshake, sizeof(int32_t), MSG_WAITALL);
	if (bytes <= 0)
	{
		log_error(logger, "Error al recibir handshake del cliente");
		return -1;
	}

	if (handshake == 1)
	{
		bytes = send(socket_fd, &resultOk, sizeof(int32_t), 0);
		if (bytes <= 0)
		{
			log_error(logger, "Error al enviar resultado OK del handshake");
			return -1;
		}
		else
		{
			log_info(logger, "Handshake exitoso con cliente");
			return 0;
		}
	}
	else
	{
		bytes = send(socket_fd, &resultError, sizeof(int32_t), 0);
		if (bytes <= 0)
		{
			log_error(logger, "Error al enviar resultado ERROR del handshake");
		}
		log_error(logger, "Error: handshake inválido recibido del cliente");
		return -1;
	}

	return -1;
}

int _procesar_handshake_servidor(int socket_fd, role_code *rol_cliente)
{
	ssize_t bytes;
	int32_t resultado_ok = 0;

	bytes = recv(socket_fd, rol_cliente, sizeof(role_code), MSG_WAITALL);
	if (bytes <= 0)
	{
		log_error(logger, "Error al recibir handshake del cliente");
		return -1;
	}

	bytes = send(socket_fd, &resultado_ok, sizeof(int32_t), 0);
	if (bytes <= 0)
	{
		log_error(logger, "Error al enviar resultado OK del handshake");
		return -1;
	}

	return 0;
}

char *config_get_required(t_config *config, char *key)
{
	if (!config_has_property(config, key))
	{
		log_error(logger, "No se encontro la propiedad %s en el archivo config", key);
		abort();
	}
	return config_get_string_value(config, key);
}