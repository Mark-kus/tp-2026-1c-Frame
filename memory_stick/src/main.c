#include <main.h>

// Definir logger como variable global
t_log *logger;

int main(int argc, char *argv[])
{
    if (argc < 3)
    {
        fprintf(stderr, "Uso: %s <path_archivo_config> <tamano>\n", argv[0]);
        return EXIT_FAILURE;
    }

    char *path_config = argv[1];
    // char *size_str = argv[2];

    t_config *config = config_create(path_config);
    if (config == NULL)
    {
        fprintf(stderr, "No se pudo cargar el archivo de configuración: %s\n", path_config);
        return EXIT_FAILURE;
    }

    char *log_level = config_get_required(config, "LOG_LEVEL");

    logger = log_create("memory_stick.log", "STICK", true, log_level_from_string(log_level));
    if (logger == NULL)
    {
        config_destroy(config);
        return EXIT_FAILURE;
    }

    char *puerto_escucha = config_get_required(config, "PORT_MEMORY_STICK");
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
            close(*fd_conexion_ptr);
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
