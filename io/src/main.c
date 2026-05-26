#include "main.h"

t_log *logger;
t_config *configuracion;

typedef enum {
    IO_STDIN,
    IO_STDOUT,
    IO_SLEEP
} t_tipo_interfaz;

static t_tipo_interfaz obtener_tipo_interfaz(const char *tipo_interfaz)
{
    if (strcmp(tipo_interfaz, "STDIN") == 0)
        return IO_STDIN;

    if (strcmp(tipo_interfaz, "STDOUT") == 0)
        return IO_STDOUT;

    return IO_SLEEP;
}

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
    t_tipo_interfaz tipo = obtener_tipo_interfaz(tipo_interfaz);

    configuracion = config_create(path_config);
    if (!configuracion) abort();

    char *log_level = config_get_required(configuracion, "LOG_LEVEL");

    logger = log_create("io.log", "IO", true, log_level_from_string(log_level));
    if (!logger) abort();

    int conexion_io = handshake_io();

    if (conexion_io == EXIT_FAILURE){
        log_error(logger, "No se pudo establecer la conexión con Kernel Scheduler");
        log_destroy(logger);
        config_destroy(configuracion);
        return EXIT_FAILURE;
    }

    while (1) {
        switch (tipo) {
        case IO_STDIN:
            atender_solicitud(&conexion_io);
            break;

        case IO_STDOUT:
        case IO_SLEEP:
            t_paquete *solicitud = recibir_paquete_socket(conexion_io);

            if (solicitud == NULL){
                log_error(logger, "Error al recibir solicitud de IO");
                close(conexion_io);
                log_destroy(logger);
                config_destroy(configuracion);
                return EXIT_FAILURE;
            }

            if (strcmp(tipo_interfaz, "STDOUT") == 0 && solicitud->codigo_operacion == OP_STDOUT_WRITE){
                atender_stdout(conexion_io, solicitud);
            } else if (strcmp(tipo_interfaz, "SLEEP") == 0 && solicitud->codigo_operacion == OP_SLEEP){
                atender_sleep(conexion_io, solicitud);
            } else {
                log_error(logger, "Operacion invalida para el tipo de IO");
            }

            eliminar_paquete(solicitud);
            break;

        default:
            log_error(logger, "Tipo de IO invalido");
            close(conexion_io);
            log_destroy(logger);
            config_destroy(configuracion);
            return EXIT_FAILURE;
        }
    }

    log_destroy(logger);
    config_destroy(configuracion);

    return 0;
}