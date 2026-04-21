#include "main.h"

// Definir logger como variable global
t_log *logger;

int main(int argc, char *argv[])
{
    //char* config=argv[1];
    //char* nombre_io=argv[2];
    logger = log_create("io.log", "IO", true, LOG_LEVEL_INFO);

    int conexion_io;
    char *puerto, *ip;
    t_config *configuracion_io;

    configuracion_io = config_create("io.config");
    if (configuracion_io == NULL)
    {
        abort();
    }

    ip = config_get_string_value(configuracion_io, "IP_KERNEL_SCHEDULER");
    puerto = config_get_string_value(configuracion_io, "PORT_KERNEL_SCHEDULER");

    log_info(logger, "IP: %s", ip);
    log_info(logger, "Puerto: %s", puerto);

    conexion_io = crear_conexion(ip, puerto);
    if (conexion_io == -1)
    {
        log_error(logger, "## Falló la conexión con Kernel Scheduler"); // Consultar por el uso de perror para manejo de errores
    }
    else
    {
        log_info(logger, "## Conectado a Kernel Scheduler");
    }

    // Handshake!
    // Hacer un recv bloqueante
    // Liberar logger y config
    log_destroy(logger);
    config_destroy(configuracion_io);
    // No hardcodear la IP en config sudo nano /etc/hosts -> 127.0.0.1 memoria. En .config poner IP=memoria

    return 0;
}
