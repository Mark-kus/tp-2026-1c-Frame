#include "main.h"

// Definir logger como variable global
t_log *logger;

void *conectar_sock_thread(void *fd_sock_ptr)
{
    int fd_sock = *(int *)fd_sock_ptr;

    t_log *logger = log_create("cpu.log", "cpu", true, LOG_LEVEL_INFO);

    log_info(logger, "## Conectado a Kernel Memory");
    size_t bytes;

    int32_t handshake = 1;
    int32_t result;

    bytes = send(fd_sock, &handshake, sizeof(int32_t), 0);
    if (bytes <= 0)
    {
        log_error(logger, "Error al enviar handshake a Kernel Memory");
        return NULL;
    }

    bytes = recv(fd_sock, &result, sizeof(int32_t), MSG_WAITALL);
    if (bytes <= 0)
    {
        log_error(logger, "Error al recibir respuesta de handshake de Kernel Memory (broken pipe)");
        return NULL;
    }

    if (result == 0)
    {
        // Handshake OK (resultOk = 0)
        log_info(logger, "Handshake exitoso con Kernel Memory");
    }
    else
    {
        // Handshake ERROR (resultError = -1)
        log_error(logger, "Error en el handshake con Kernel Memory");
        return NULL;
    }

    close(fd_sock);
}

int main(int argc, char *argv[])
{
    int conexion;
    char *ip;
    char *puerto;
    char *puerto_server;

    logger = log_create("scheduler.log", "SCHEDULER", true, LOG_LEVEL_TRACE);
    t_config *config = config_create("scheduler.config");

    // Leo los valores del config y los guardamos en nuestras vars
    ip = config_get_string_value(config, "IP_KERNEL_MEMORY");
    puerto = config_get_string_value(config, "PORT_KERNEL_MEMORY");
    puerto_server = config_get_string_value(config, "PORT_KERNEL_SCHEDULER");

    // loggeamos para ver que haya leido correctamente
    log_info(logger, "%s", ip);
    log_info(logger, "%s", puerto);
    log_info(logger, "Puerto escucha: %s", puerto_server);

    // 1. Conectar a memory
    conexion = crear_conexion(ip, puerto);

    // 2. Hacer handshake INMEDIATO
    pthread_t hilo_memoria;
    int *fd_mem = malloc(sizeof(int));
    *fd_mem = conexion;

    pthread_create(&hilo_memoria, NULL, conectar_sock_thread, (void *)fd_mem);
    pthread_detach(hilo_memoria);

    // Iniciamos servidor
    int server_fd = iniciar_servidor(puerto_server);

    while (1)
    {
        int cliente_fd = esperar_cliente(server_fd);

        if (cliente_fd == -1)
        {
            log_error(logger, "Error al conectar");
        }
        else
        {

            pthread_t hilo_aceptar;

            int *socket_ptr = malloc(sizeof(int));
            *socket_ptr = cliente_fd;

            pthread_create(
                &hilo_aceptar,
                NULL,
                conectar_sock_thread,
                (void *)socket_ptr);

            pthread_detach(hilo_aceptar);
            free(socket_ptr);
        }
    }
}
