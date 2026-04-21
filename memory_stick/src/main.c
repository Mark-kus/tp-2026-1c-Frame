#include <main.h>

// Definir logger como variable global
t_log *logger;

void atender_cliente(void *fd_conexion_ptr)
{
    int fd_conexion = *((int *)fd_conexion_ptr);
    free(fd_conexion_ptr);

    size_t bytes;
    int32_t handshake;
    int32_t resultOk = 0;
    int32_t resultError = -1;

    bytes = recv(fd_conexion, &handshake, sizeof(int32_t), MSG_WAITALL);
    if (bytes <= 0)
    {
        log_error(logger, "Error al recibir handshake del cliente");
        close(fd_conexion);
        return;
    }

    if (handshake == 1)
    {
        bytes = send(fd_conexion, &resultOk, sizeof(int32_t), 0);
        if (bytes <= 0)
        {
            log_error(logger, "Error al enviar resultado OK del handshake");
        }
        else
        {
            log_info(logger, "Handshake exitoso con cliente");
        }
    }
    else
    {
        bytes = send(fd_conexion, &resultError, sizeof(int32_t), 0);
        log_error(logger, "Error: handshake inválido recibido del cliente");
    }

    close(fd_conexion);
}

int main(int argc, char *argv[])
{
    char *puerto_escucha;
    logger = log_create("memory_stick.log", "STICK", true, LOG_LEVEL_INFO);

    t_config *config = config_create("memory_stick.config");
    if (config == NULL)
    {
        printf("No se pudo cargar el config\n");
        return EXIT_FAILURE;
    }

    puerto_escucha = config_get_string_value(config, "PORT_MEMORY_STICK");
    int fd_escucha = iniciar_servidor(puerto_escucha);
    if (fd_escucha == -1)
    {
        log_error(logger, "Error al iniciar servidor");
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

        *fd_conexion_ptr = accept(fd_escucha, NULL, NULL);
        pthread_create(&thread,
                       NULL,
                       (void *)atender_cliente,
                       fd_conexion_ptr);
        pthread_detach(thread);
    }

    // Nunca llega acá, pero por prolijidad:
    close(fd_escucha);
    config_destroy(config);
    log_destroy(logger);

    return EXIT_SUCCESS;
}
