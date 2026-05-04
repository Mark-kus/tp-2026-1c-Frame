#include "main.h"

// Definir logger como variable global
t_log *logger;

int main(int argc, char *argv[])
{
    if (argc < 3)
    {
        fprintf(stderr, "Uso: %s <path_archivo_config> <tipo_interfaz>\n", argv[0]);
        return EXIT_FAILURE;
    }
    // Chequear que el tipo de interfaz solo sea STDIN, STDOUT O SLEEP
    if (strcmp(argv[2], "STDIN") != 0 && strcmp(argv[2], "STDOUT") != 0 && strcmp(argv[2], "SLEEP") != 0)
    {
        fprintf(stderr, "Error: El tipo de interfaz debe ser STDIN, STDOUT o SLEEP\n");
        return EXIT_FAILURE;
    }

    char *path_config = argv[1];
    char *tipo_interfaz = argv[2];

    // Definir logger y validarlo
    logger = log_create("io.log", "IO", true, log_level_from_string(log_level));
    if (logger == NULL)
    {
        abort();
    }

    // Definir config y validarlo
    t_config *configuracion = config_create(path_config);
    if (configuracion == NULL)
    {
        abort();
        log_destroy(logger);
    }

    char *log_level = config_get_required(configuracion, "LOG_LEVEL");

    log_info(logger, "## IO de tipo %s iniciado", tipo_interfaz);

    int conexion_io;
    char *puerto, *ip;

    ip = config_get_required(configuracion, "IP_KERNEL_SCHEDULER");
    puerto = config_get_required(configuracion, "PORT_KERNEL_SCHEDULER");

    conexion_io = crear_conexion(ip, puerto);
    if (conexion_io == -1)
    {
        log_error(logger, "## Falló la conexión con Kernel Scheduler");
        log_destroy(logger);
        config_destroy(configuracion);
        return EXIT_FAILURE;
    }
    else
    {
        if (realizar_handshake_cliente(conexion_io) == -1)
        {
            close(conexion_io);
            log_destroy(logger);
            config_destroy(configuracion);
            return EXIT_FAILURE;
        }
        log_info(logger, "## Conectado a Kernel Scheduler");
        // Ya conectado, debe quedar esperando a recibir nuevas instrucciones del Kernel Scheduler

        close(conexion_io);
    }

    // Liberar logger y config
    log_destroy(logger);
    config_destroy(configuracion);

    return 0;
}
