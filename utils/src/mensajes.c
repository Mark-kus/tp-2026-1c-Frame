#include "mensajes.h"

int recibir_operacion(int socket_cliente){
	int cod_op;
	if (recv(socket_cliente, &cod_op, sizeof(int), MSG_WAITALL) > 0)
		return cod_op;
	else{
		close(socket_cliente);
		return -1;
	}
}

void *recibir_buffer(uint32_t *size, int socket_cliente){
	void *buffer;

	if (recv(socket_cliente, size, sizeof(uint32_t), MSG_WAITALL) <= 0){
		log_error(logger, "Error al recibir el tamanio del buffer");
		return NULL;
	}

	if (*size <= 0){
		log_error(logger, "Tamanio de buffer invalido");
		return NULL;
	}

	buffer = malloc(*size);
	if (buffer == NULL){
		log_error(logger, "No se pudo reservar memoria para el buffer");
		return NULL;
	}

	if (recv(socket_cliente, buffer, *size, MSG_WAITALL) <= 0){
		log_error(logger, "Error al recibir el contenido del buffer");
		free(buffer);
		return NULL;
	}

	return buffer;
}

t_paquete* recibir_paquete_socket(int socket){
    t_paquete* paquete = malloc(sizeof(t_paquete));
    paquete->buffer = malloc(sizeof(t_buffer));

    int cod_op = recibir_operacion(socket);

    if (cod_op == -1){
        eliminar_paquete(paquete);
        return NULL;
    }

    paquete->codigo_operacion = cod_op;
    paquete->buffer->stream = recibir_buffer(&(paquete->buffer->size), socket);

    if (paquete->buffer->stream == NULL){
        eliminar_paquete(paquete);
        return NULL;
    }

    return paquete;
}

/*
* Enviar un paquete por socket
* socket: descriptor del socket al que se enviará el paquete
* paquete: direccion de memoria de laestructura t_paquete que contiene el código de operación y el buffer a enviar
*/
int enviar_paquete(int socket, t_paquete* paquete){
    int bytes_totales = sizeof(op_code) + sizeof(int) + paquete->buffer->size;
    void* a_enviar = malloc(bytes_totales);
    int offset = 0;

    memcpy((char*)a_enviar + offset, &(paquete->codigo_operacion), sizeof(op_code));
    offset += sizeof(op_code);

    memcpy((char*)a_enviar + offset, &(paquete->buffer->size), sizeof(int));
    offset += sizeof(int);

    memcpy((char*)a_enviar + offset, paquete->buffer->stream, paquete->buffer->size);

    int enviados = 0;

    while (enviados < bytes_totales) {
        int r = send(socket, (char*)a_enviar + enviados, bytes_totales - enviados, 0);

        if (r <= 0){
            free(a_enviar);
            return -1;
        }

        enviados += r;
    }

    free(a_enviar);

    return enviados;
}

/*
* Liberar la memoria de un paquete 
* paquete: direccion de memoria de laestructura t_paquete que contiene el código de operación y el buffer a enviar
*/
void eliminar_paquete(t_paquete* paquete){
    if (paquete == NULL)
        return;

    if (paquete->buffer != NULL){
        if (paquete->buffer->stream != NULL)
            free(paquete->buffer->stream);

        free(paquete->buffer);
    }

    free(paquete);
}