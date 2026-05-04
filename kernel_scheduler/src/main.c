#include "main.h"

// Definir logger como variable global
t_log *logger;

int main(int argc, char *argv[])
{
    int conexion;
    char *ip;
    char *puerto;
    char *puerto_server;

    logger = log_create("scheduler.log", "SCHEDULER", true, LOG_LEVEL_TRACE);
    if (logger == NULL)
    {
        return EXIT_FAILURE;
    }

    t_config *config = config_create("scheduler.config");
    if (config == NULL)
    {
        log_error(logger, "No se pudo cargar el archivo de configuración");
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    // Leo los valores del config y los guardamos en nuestras vars
    ip = config_get_required(config, "IP_KERNEL_MEMORY");
    puerto = config_get_required(config, "PORT_KERNEL_MEMORY");
    puerto_server = config_get_required(config, "PORT_KERNEL_SCHEDULER");

    // loggeamos para ver que haya leido correctamente
    log_info(logger, "%s", ip);
    log_info(logger, "%s", puerto);
    log_info(logger, "Puerto escucha: %s", puerto_server);

    // 1. Conectar a memory
    conexion = crear_conexion(ip, puerto);
    if (conexion == -1)
    {
        log_error(logger, "No se pudo conectar a Kernel Memory");
        config_destroy(config);
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    // 2. Hacer handshake INMEDIATO
    pthread_t hilo_memoria;
    int *fd_mem = malloc(sizeof(int));
    if (fd_mem == NULL)
    {
        close(conexion);
        config_destroy(config);
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    *fd_mem = conexion;

    if (pthread_create(&hilo_memoria, NULL, conectar_sock, (void *)fd_mem) != 0)
    {
        free(fd_mem);
        close(conexion);
        config_destroy(config);
        log_destroy(logger);
        return EXIT_FAILURE;
    }
    pthread_detach(hilo_memoria);

    // Iniciamos servidor
    int server_fd = iniciar_servidor(puerto_server);
    if (server_fd == -1)
    {
        close(conexion);
        config_destroy(config);
        log_destroy(logger);
        return EXIT_FAILURE;
    }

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
            if (socket_ptr == NULL)
            {
                close(cliente_fd);
                continue;
            }

            *socket_ptr = cliente_fd;

            if (pthread_create(
                    &hilo_aceptar,
                    NULL,
                    atender_sock,
                    (void *)socket_ptr) != 0)
            {
                free(socket_ptr);
                close(cliente_fd);
                continue;
            }

            pthread_detach(hilo_aceptar);
        }
    }
}
