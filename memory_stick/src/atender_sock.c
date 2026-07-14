#include "atender_sock.h"
#include <string.h>

// TODO: Reemplazar esta función dentro de la que existe en utils cuando se decida migrar todos los módulos a este formato

int procesar_handshake_servidor(int socket_fd, role_code *rol_cliente)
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

// Enviar respuesta de OK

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

// Realizar escritura de lo especificado

static int procesar_escritura(int fd, t_paquete *paquete, t_memoria_stick *memoria)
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

    return enviar_ok(fd);
}

// Realizar lectura de la seccion especificada

static int procesar_lectura(int fd, t_paquete *paquete, t_memoria_stick *memoria)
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

    return enviar_y_eliminar_paquete(fd, OP_OK, datos_leidos, cantidad_bytes);
}

// Notificar tamanio al KM

int notificar_tamanio_a_kernel_memory(int fd_kernel_memory, uint32_t tamanio_memoria)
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

// Tomar el cliente y asegurarse que es un CPU antes de derivarlo a atender

void *atender_sock(void *args_ptr)
{
    t_atender_args *args = (t_atender_args *)args_ptr;
    int fd_cpu = args->fd_cpu;
    t_memoria_stick *memoria = args->memoria;
    free(args_ptr);

    role_code rol_cliente;
    if (procesar_handshake_servidor(fd_cpu, &rol_cliente) == -1)
    {
        close(fd_cpu);
        return NULL;
    }

    switch (rol_cliente)
    {
    case ROLE_CPU:
        log_info(logger, "Cliente conectado: CPU");
        break;
    default:
        log_error(logger, "Rol no soportado: %d", rol_cliente);
        close(fd_cpu);
        return NULL;
    }

    atender_tarea(fd_cpu, memoria);

    close(fd_cpu);

    return NULL;
}

// Tomar el OP_CODE y ejecutarlo

void atender_tarea(int fd, t_memoria_stick *memoria)
{
    while (1)
    {
        t_paquete *paquete = recibir_paquete_socket(fd);
        if (paquete == NULL)
        {
            break;
        }

        int resultado = 0;
        switch (paquete->codigo_operacion)
        {
        case OP_MEMORY_WRITE:
            resultado = procesar_escritura(fd, paquete, memoria);
            break;
        case OP_MEMORY_READ:
            resultado = procesar_lectura(fd, paquete, memoria);
            break;
        default:
            log_error(logger, "Operacion no soportada: %d", paquete->codigo_operacion);
            resultado = -1;
            break;
        }

        eliminar_paquete(paquete);

        if (resultado <= 0)
        {
            break;
        }
    }
}
