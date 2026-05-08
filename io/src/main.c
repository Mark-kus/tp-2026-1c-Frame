#include "main.h"

t_log *logger;
t_config *configuracion;

int main(int argc, char *argv[])
{
    if (argc < 3){
        fprintf(stderr, "Uso: %s <config> <tipo>\n", argv[0]);
        return EXIT_FAILURE;
    }

    if (strcmp(argv[2], "STDIN") != 0 &&
        strcmp(argv[2], "STDOUT") != 0 &&
        strcmp(argv[2], "SLEEP") != 0){
        fprintf(stderr, "Tipo inválido\n");
        return EXIT_FAILURE;
    }

    char *path_config = argv[1];
    char *tipo_interfaz = argv[2];

    configuracion = config_create(path_config);
    if (!configuracion) abort();

    char *log_level = config_get_required(configuracion, "LOG_LEVEL");

    logger = log_create("io.log", "IO", true, log_level_from_string(log_level));
    if (!logger) abort();

    int conexion_io = handshake_io();

    if (conexion_io != EXIT_FAILURE){
        while (1) {
            atender_solicitud(&conexion_io);
        }
        // if (strcmp(tipo_interfaz, "STDIN") == 0){
        //     atender_stdin(&conexion_io);
        // } else  if (strcmp(tipo_interfaz, "STDOUT") == 0){
        //     printf("Atendiendo STDOUT\n");
        //     //atender_stdout(&conexion_io);
        // } else if (strcmp(tipo_interfaz, "SLEEP") == 0){
        //     printf("Atendiendo SLEEP\n");
        //     //atender_sleep(&conexion_io);
        // }
    }

    close(conexion_io);

    log_destroy(logger);
    config_destroy(configuracion);

    return 0;
}