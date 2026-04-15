#include "main.h"

int main(int argc, char *argv[])
{
    int conexion;
    char *ip;
    char *puerto;

    t_log *logger = log_create("scheduler.log", "SCHEDULER", true, LOG_LEVEL_INFO);
    t_config *config = config_create("scheduler.config");

    // Leo los valores del config y los guardamos en nuestras vars
    ip = config_get_string_value(config, "IP");
    puerto = config_get_string_value(config, "PUERTO");

    // loggeamos para ver que haya leido correctamente
    log_info(logger, "%s", ip);
    log_info(logger, "%s", puerto);

    // creamos conexion
    conexion = crear_conexion(ip, puerto);
}
