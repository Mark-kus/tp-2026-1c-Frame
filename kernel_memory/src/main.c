#include "main.h"
#include "gestor_contexto.h"
#include "gestor_segmentos.h"

// Definir logger como variable global
t_log *logger;

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        fprintf(stderr, "Uso: %s <path_archivo_config>\n", argv[0]);
        abort();
    }

    char *path_config = argv[1];

    t_config *config = config_create(path_config);
    if (config == NULL)
    {
        fprintf(stderr, "No se pudo cargar el archivo de configuración: %s\n", path_config);
        abort();
    }

    char *log_level = config_get_required(config, "LOG_LEVEL");
    char *scripts_basepath = config_get_required(config, "SCRIPTS_BASEPATH");

    logger = log_create("kernel_memory.log", "MEMORIA", true, log_level_from_string(log_level));
    if (logger == NULL)
    {
        config_destroy(config);
        abort();
    }

    // Tamaño máximo de segmento (usado por la MMU del CPU vía OP_MEMORY_LAYOUT_REQUEST)
    char *segment_max_str = config_get_required(config, "SEGMENT_MAX_SIZE");
    uint32_t tam_max_segmento = (uint32_t)strtoul(segment_max_str, NULL, 10);

    gestor_instrucciones_init(scripts_basepath);
    gestor_contexto_init();
    gestor_segmentos_init(tam_max_segmento);
    log_info(logger, "Scripts basepath configurado: %s", scripts_basepath);

    char *puerto_escucha = config_get_required(config, "PORT_KERNEL_MEMORY");
    int fd_escucha = iniciar_servidor(puerto_escucha);
    if (fd_escucha == -1)
    {
        log_error(logger, "Error al iniciar servidor");
        gestor_instrucciones_destroy();
        config_destroy(config);
        log_destroy(logger);
        logger = NULL;
        abort();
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
        if (fd_conexion_ptr == NULL)
        {
            continue;
        }

        *fd_conexion_ptr = esperar_cliente(fd_escucha);
        if (*fd_conexion_ptr == -1)
        {
            free(fd_conexion_ptr);
            continue;
        }

        if (pthread_create(&thread,
                           NULL,
                           atender_sock,
                           fd_conexion_ptr) != 0)
        {
            close(*fd_conexion_ptr);
            free(fd_conexion_ptr);
            continue;
        }
        pthread_detach(thread);
    }

    close(fd_escucha);
    gestor_instrucciones_destroy();
    gestor_contexto_destroy();
    gestor_segmentos_destroy();
    config_destroy(config);
    log_destroy(logger);
    logger = NULL;

    return EXIT_SUCCESS;
}