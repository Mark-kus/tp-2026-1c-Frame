#include "atender_sock.h"
#include <string.h>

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

// Notificar tamanio y puerto de escucha al KM

int notificar_tamanio_a_kernel_memory(int fd_kernel_memory, uint32_t tamanio_memoria, uint32_t puerto_escucha)
{
    // Payload: [uint32 tamanio][uint32 puerto_de_escucha]
    //
    // El puerto va explícito porque Kernel Memory NO lo puede deducir: del accept() sólo
    // saca el puerto EFÍMERO de origen de esta conexión saliente, que no es donde el
    // stick escucha. Las CPUs se conectan al stick usando lo que KM les reporta en el
    // layout, así que si acá mandáramos el efímero nunca lo encontrarían.
    uint32_t *payload = malloc(sizeof(uint32_t) * 2);
    if (payload == NULL)
    {
        log_error(logger, "No se pudo reservar payload para notificar tamanio");
        return -1;
    }

    payload[0] = tamanio_memoria;
    payload[1] = puerto_escucha;

    if (enviar_y_eliminar_paquete(fd_kernel_memory, OP_AGREGAR_STICK, payload, sizeof(uint32_t) * 2) <= 0)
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
    int fd_cpu = args->fd;
    t_memoria_stick *memoria = args->memoria;
    bool requiere_handshake = args->requiere_handshake;
    free(args_ptr);

    // La conexion con Kernel Memory ya se presento en main() (el stick es el cliente
    // ahi), asi que no hay handshake que procesar: si lo hicieramos, leeriamos el
    // primer OP_MEMORY_READ como si fuera un role_code y cerrariamos la conexion.
    if (requiere_handshake)
    {
        role_code rol_cliente;
        if (_procesar_handshake_servidor(fd_cpu, &rol_cliente) == -1)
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
    }
    else
    {
        log_info(logger, "Atendiendo pedidos de memoria de Kernel Memory");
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
        case OP_IDENTIFICAR_CPU:
        {
            // [largo][id]. Llega apenas la CPU termina el handshake, y es lo único que
            // nos dice QUÉ CPU se conectó: por el accept() sólo tenemos su socket.
            uint32_t largo = 0;

            if (paquete->buffer->size < sizeof(uint32_t))
            {
                log_error(logger, "OP_IDENTIFICAR_CPU truncado");
                break;
            }

            memcpy(&largo, paquete->buffer->stream, sizeof(uint32_t));

            if (paquete->buffer->size < sizeof(uint32_t) + largo)
            {
                log_error(logger, "OP_IDENTIFICAR_CPU con id truncado");
                break;
            }

            char *id_cpu = malloc(largo + 1);
            memcpy(id_cpu, (char *)paquete->buffer->stream + sizeof(uint32_t), largo);
            id_cpu[largo] = '\0';

            log_info(logger, "## CPU %s Conectada", id_cpu);
            free(id_cpu);

            // OJO: el loop de abajo corta con `resultado <= 0`. Los demás casos dejan
            // ahí lo que devuelve enviar_ok() (bytes enviados, > 0). Este mensaje no
            // lleva respuesta, así que hay que marcar el "seguimos" a mano: sin esto el
            // stick le cerraba el socket a la CPU apenas se identificaba, y la primera
            // escritura moría con el proceso finalizado por ERROR_CPU.
            resultado = 1;
            break;
        }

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
