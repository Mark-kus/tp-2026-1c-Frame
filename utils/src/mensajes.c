#include "mensajes.h"

int recibir_operacion(int socket_cliente)
{
	int cod_op;
	if (recv(socket_cliente, &cod_op, sizeof(int), MSG_WAITALL) > 0)
		return cod_op;
	else
	{
		close(socket_cliente);
		return -1;
	}
}

void *recibir_buffer(int *size, int socket_cliente)
{
	void *buffer;

	if (recv(socket_cliente, size, sizeof(int), MSG_WAITALL) <= 0)
	{
		log_error(logger, "Error al recibir el tamanio del buffer");
		return NULL;
	}

	if (*size <= 0)
	{
		log_error(logger, "Tamanio de buffer invalido");
		return NULL;
	}

	buffer = malloc(*size);
	if (buffer == NULL)
	{
		log_error(logger, "No se pudo reservar memoria para el buffer");
		return NULL;
	}

	if (recv(socket_cliente, buffer, *size, MSG_WAITALL) <= 0)
	{
		log_error(logger, "Error al recibir el contenido del buffer");
		free(buffer);
		return NULL;
	}

	return buffer;
}

t_list *recibir_paquete(int socket_cliente)
{
	int size;
	int desplazamiento = 0;
	void *buffer;
	t_list *valores = list_create();
	int tamanio;

	buffer = recibir_buffer(&size, socket_cliente);
	if (buffer == NULL)
	{
		return valores;
	}

	while (desplazamiento < size)
	{
		memcpy(&tamanio, (char *)buffer + desplazamiento, sizeof(int));
		desplazamiento += sizeof(int);
		char *valor = malloc(tamanio);
		if (valor == NULL)
		{
			log_error(logger, "No se pudo reservar memoria para un valor del paquete");
			break;
		}
		memcpy(valor, (char *)buffer + desplazamiento, tamanio);
		desplazamiento += tamanio;
		list_add(valores, valor);
	}
	free(buffer);
	return valores;
}

void recibir_mensaje(int socket_cliente)
{
	int size;
	char *buffer = recibir_buffer(&size, socket_cliente);
	if (buffer == NULL)
	{
		return;
	}
	log_info(logger, "Me llego el mensaje %s", buffer);
	free(buffer);
}