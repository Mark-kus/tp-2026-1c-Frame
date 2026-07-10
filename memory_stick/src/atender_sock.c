#include "atender_sock.h"
#include <string.h>

// TODO: Reemplazar esta función dentro de la que existe en utils cuando se decida migrar todos los módulos a este formato

int procesar_handshake_servidor(int socket_fd)
{
    ssize_t bytes;
    role_code rol_cliente;
    int32_t resultOk = 0;
    int32_t resultError = -1;

    bytes = recv(socket_fd, &rol_cliente, sizeof(role_code), MSG_WAITALL);
    if (bytes <= 0)
    {
        log_error(logger, "Error al recibir handshake del cliente");
        return -1;
    }

    if (rol_cliente == ROLE_CPU)
    {
        bytes = send(socket_fd, &resultOk, sizeof(int32_t), 0);
        if (bytes <= 0)
        {
            log_error(logger, "Error al enviar resultado OK del handshake");
            return -1;
        }
        else
        {
            log_info(logger, "Handshake exitoso con CPU");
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
        log_error(logger, "Error: handshake inválido recibido del cliente: No es CPU.");
        return -1;
    }

    return -1;
}

static int enviar_ok(int fd_destino)
{
    int *resultado = malloc(sizeof(int));
    if (resultado == NULL)
    {
        log_error(logger, "No se pudo reservar respuesta OK");
        return -1;
    }

    *resultado = 0;
    return enviar_y_eliminar_paquete(fd_destino, OP_OK, resultado, sizeof(int));
}

static int procesar_escritura_cpu(int fd_cpu, t_paquete *paquete, t_memoria_stick *memoria)
{
    if (paquete->buffer == NULL || paquete->buffer->stream == NULL || paquete->buffer->size < sizeof(uint32_t) * 2)
    {
        log_error(logger, "Paquete OP_MEMORY_WRITE invalido");
        return -1;
    }

    uint32_t direccion_fisica = 0;
    uint32_t cantidad_bytes = 0;
    memcpy(&direccion_fisica, paquete->buffer->stream, sizeof(uint32_t));
    memcpy(&cantidad_bytes, (char *)paquete->buffer->stream + sizeof(uint32_t), sizeof(uint32_t));

    uint32_t expected_size = sizeof(uint32_t) * 2 + cantidad_bytes;
    if (paquete->buffer->size != expected_size)
    {
        log_error(logger, "Payload OP_MEMORY_WRITE inconsistente. size_recibido=%u size_esperado=%u",
                  paquete->buffer->size, expected_size);
        return -1;
    }

    void *datos = (char *)paquete->buffer->stream + sizeof(uint32_t) * 2;
    if (memoria_stick_escribir(memoria, direccion_fisica, cantidad_bytes, datos) != 0)
    {
        return -1;
    }

    return enviar_ok(fd_cpu);
}

static int procesar_lectura_cpu(int fd_cpu, t_paquete *paquete, t_memoria_stick *memoria)
{
    if (paquete->buffer == NULL || paquete->buffer->stream == NULL || paquete->buffer->size != sizeof(uint32_t) * 2)
    {
        log_error(logger, "Paquete OP_MEMORY_READ invalido");
        return -1;
    }

    uint32_t direccion_fisica = 0;
    uint32_t cantidad_bytes = 0;
    memcpy(&direccion_fisica, paquete->buffer->stream, sizeof(uint32_t));
    memcpy(&cantidad_bytes, (char *)paquete->buffer->stream + sizeof(uint32_t), sizeof(uint32_t));

    void *datos_leidos = NULL;
    if (memoria_stick_leer(memoria, direccion_fisica, cantidad_bytes, &datos_leidos) != 0)
    {
        return -1;
    }

    return enviar_y_eliminar_paquete(fd_cpu, OP_OK, datos_leidos, cantidad_bytes);
}

int notificar_tamano_a_kernel_memory(int fd_kernel_memory, uint32_t tamanio_memoria)
{
    uint32_t *payload_tamanio = malloc(sizeof(uint32_t));
    if (payload_tamanio == NULL)
    {
        log_error(logger, "No se pudo reservar payload para notificar tamanio");
        return -1;
    }

    *payload_tamanio = tamanio_memoria;
    if (enviar_y_eliminar_paquete(fd_kernel_memory, OP_MEMORY_CREATE_SEGMENT, payload_tamanio, sizeof(uint32_t)) <= 0)
    {
        log_error(logger, "No se pudo notificar tamanio al Kernel Memory");
        return -1;
    }

    t_paquete *respuesta = recibir_paquete_socket(fd_kernel_memory);
    if (respuesta == NULL)
    {
        log_error(logger, "Kernel Memory cerro la conexion luego de notificar tamanio");
        return -1;
    }

    int resultado = 0;
    if (respuesta->codigo_operacion != OP_OK)
    {
        log_error(logger, "Kernel Memory respondio opcode inesperado al notificar tamanio: %d", respuesta->codigo_operacion);
        resultado = -1;
    }

    eliminar_paquete(respuesta);

    return resultado;
}

void *atender_sock(void *args_ptr)
{
    t_atender_cpu_args *args = (t_atender_cpu_args *)args_ptr;
    int fd_cpu = args->fd_cpu;
    t_memoria_stick *memoria = args->memoria;
    free(args_ptr);

    if (procesar_handshake_servidor(fd_cpu) == -1)
    {
        close(fd_cpu);
        return NULL;
    }

    while (1)
    {
        t_paquete *paquete = recibir_paquete_socket(fd_cpu);
        if (paquete == NULL)
        {
            break;
        }

        int resultado = 0;
        switch (paquete->codigo_operacion)
        {
        case OP_MEMORY_WRITE:
            resultado = procesar_escritura_cpu(fd_cpu, paquete, memoria);
            break;
        case OP_MEMORY_READ:
            resultado = procesar_lectura_cpu(fd_cpu, paquete, memoria);
            break;
        default:
            log_error(logger, "Operacion no soportada desde CPU: %d", paquete->codigo_operacion);
            resultado = -1;
            break;
        }

        eliminar_paquete(paquete);

        if (resultado <= 0)
        {
            break;
        }
    }

    close(fd_cpu);

    return NULL;
}
