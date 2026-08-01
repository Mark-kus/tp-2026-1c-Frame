#include "main.h"

t_log *logger;
t_config *configuracion;

void *atender_solicitud(void *arg);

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

    // Las 3 IO (STDIN/STDOUT/SLEEP) corren a la vez contra el mismo config, así que
    // el nombre del log se deriva del tipo (único por instancia). LOG_FILE lo pisa
    // si está definido. No se libera: vive lo que vive el proceso.
    char *log_file = config_has_property(configuracion, "LOG_FILE")
                         ? strdup(config_get_string_value(configuracion, "LOG_FILE"))
                         : string_from_format("io_%s.log", tipo_interfaz);
    if (!log_file) abort();

    logger = log_create(log_file, "IO", true, log_level_from_string(log_level));
    if (!logger) abort();

    int conexion_io = handshake_io(tipo_interfaz);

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

void *atender_solicitud(void *arg){
    int fd_conexion = *(int*)arg;
    

    t_paquete* solicitud_kernel_scheduler = recibir_paquete_socket(fd_conexion);

    if (solicitud_kernel_scheduler == NULL){
        log_error(logger, "Error al recibir solicitud");
        close(fd_conexion);
        return NULL;
    }

    switch (solicitud_kernel_scheduler->codigo_operacion){
        case OP_STDIN_REQUEST:
            atender_stdin(fd_conexion, solicitud_kernel_scheduler);
            break;
        case OP_STDOUT_REQUEST:
            atender_stdout(fd_conexion, solicitud_kernel_scheduler);
            break;
        case OP_SLEEP_REQUEST:
            atender_sleep(fd_conexion, solicitud_kernel_scheduler);
            break;

        default:
            log_error(logger,"Operacion desconocida");
            break;
    }

    eliminar_paquete(solicitud_kernel_scheduler);

    return NULL;
}