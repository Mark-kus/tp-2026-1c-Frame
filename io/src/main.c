#include "main.h"

// Definir logger como variable global
t_log *logger;

int main(int argc, char *argv[])
{
    if (argc < 3){
        fprintf(stderr, "Uso: %s <path_archivo_config> <tipo_interfaz>\n", argv[0]);
        return EXIT_FAILURE;
    }

    // Chequear que el tipo de interfaz solo sea STDIN, STDOUT O SLEEP
    // if (strcmp(argv[2], "STDIN") != 0 && strcmp(argv[2], "STDOUT") != 0 && strcmp(argv[2], "SLEEP") != 0){
    //     fprintf(stderr, "Error: El tipo de interfaz debe ser STDIN, STDOUT o SLEEP\n");
    //     return EXIT_FAILURE;
    // }

    // Chequear que el tipo de interfaz solo sea STDIN, STDOUT O SLEEP
    if (argv[2] != OP_STDIN_REQUEST && argv[2] != OP_STDOUT_WRITE && argv[2] != OP_SLEEP){
        fprintf(stderr, "Error: El tipo de interfaz debe ser STDIN, STDOUT o SLEEP\n");
        return EXIT_FAILURE;
    }

    char *path_config = argv[1];
    char *tipo_interfaz = argv[2];

    // Definir config y validarlo
    t_config *configuracion = config_create(path_config);
    if (configuracion == NULL){
        abort();
    }

    char *log_level = config_get_required(configuracion, "LOG_LEVEL");

    // Definir logger y validarlo
    logger = log_create("io.log", "IO", true, log_level_from_string(log_level));
    if (logger == NULL){
        abort();
    }

    int conexion_io = handshake_io();

    if(conexion_io != EXIT_FAILURE){
        switch (tipo_interfaz){
        case OP_STDIN_REQUEST:
            atender_stdin(conexion_io);
            break;

        case OP_STDOUT_WRITE:
        //TODO: implementar atender_stdout
            atender_stdout(conexion_io);
            break;

         case OP_SLEEP:
        //TODO: implementar atender_sleep
            atender_sleep(conexion_io);
            break;
        
        default:
            abort();
            break;
        }
    }

    close(conexion_io);

    // Liberar logger y config
    log_destroy(logger);
    config_destroy(configuracion);

    return 0;
}
