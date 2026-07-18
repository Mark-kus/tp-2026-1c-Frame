#include "handshake_io.h"
#include <string.h>

static role_code rol_desde_tipo(char *tipo_interfaz)
{
    if (strcmp(tipo_interfaz, "STDIN") == 0)
        return ROLE_IO_STDIN;
    if (strcmp(tipo_interfaz, "STDOUT") == 0)
        return ROLE_IO_STDOUT;
    return ROLE_IO_SLEEP; // ya se validó en main.c que es uno de los 3 tipos
}

int handshake_io(char *tipo_interfaz) {
    int conexion_io;
    char *puerto, *ip;

    ip = config_get_required(configuracion, "IP_KERNEL_SCHEDULER");
    puerto = config_get_required(configuracion, "PORT_KERNEL_SCHEDULER");

    conexion_io = crear_conexion(ip, puerto);
    if (conexion_io == -1)
    {
        log_error(logger, "## Falló la conexión con Kernel Scheduler");
        return -1;
    }
    else
    {
        if (_realizar_handshake_cliente(conexion_io, rol_desde_tipo(tipo_interfaz)) == -1)
        {
            close(conexion_io);
            return -1;
        }
        log_info(logger, "## Conectado a Kernel Scheduler");
        // Ya conectado, debe quedar esperando a recibir nuevas instrucciones del Kernel Scheduler

        return conexion_io;
    }
}