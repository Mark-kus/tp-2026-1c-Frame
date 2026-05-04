#include "handshake_io.h"

int handshake_io() {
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

        return conexion_io;
    }
}