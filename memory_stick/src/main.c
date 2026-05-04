#include <main.h>

// Definir logger como variable global
t_log *logger;

int main(int argc, char *argv[])
{
    char *puerto_escucha;
    logger = log_create("memory_stick.log", "STICK", true, LOG_LEVEL_INFO);
    if (logger == NULL)
    {
        return EXIT_FAILURE;
    }

    t_config *config = config_create("memory_stick.config");
    if (config == NULL)
    {
        printf("No se pudo cargar el config\n");
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    puerto_escucha = config_get_required(config, "PORT_MEMORY_STICK");
    int fd_escucha = iniciar_servidor(puerto_escucha);
    if (fd_escucha == -1)
    {
        log_error(logger, "Error al iniciar servidor");
        log_destroy(logger);
        config_destroy(config);
        return EXIT_FAILURE;
    }
    else
    {
        log_info(logger, "Servidor listo para recibir al cliente");
    }

    // Loop principal
    while (1)
    {
        pthread_t thread;
        int *fd_conexion_ptr = malloc(sizeof(int));
        if (fd_conexion_ptr == NULL)
        {
            continue;
        }

        *fd_conexion_ptr = esperar_cliente(fd_escucha);
        if (*fd_conexion_ptr == -1)
        {
            free(fd_conexion_ptr);
            continue;
        }

        if (pthread_create(&thread,
                           NULL,
                           atender_sock,
                           fd_conexion_ptr) != 0)
        {
            free(fd_conexion_ptr);
            continue;
        }
        pthread_detach(thread);
    }

    // Nunca llega acá, pero por prolijidad:
    close(fd_escucha);
    config_destroy(config);
    log_destroy(logger);

    return EXIT_SUCCESS;
}
