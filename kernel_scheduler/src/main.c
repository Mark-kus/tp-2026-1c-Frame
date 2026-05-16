#include "main.h"
#include "largo_plazo.h"

// Definir logger como variable global
t_log *logger;

int main(int argc, char *argv[])
{
    if (argc < 3)
    {
        fprintf(stderr, "Uso: %s <path_archivo_config> <path_proceso_inicial>\n", argv[0]);
        return EXIT_FAILURE;
    }

    char *path_config = argv[1];

    t_config *config = config_create(path_config);
    if (config == NULL)
    {
        fprintf(stderr, "No se pudo cargar el archivo de configuración: %s\n", path_config);
        return EXIT_FAILURE;
    }

    char *log_level = config_get_required(config, "LOG_LEVEL");

    logger = log_create("scheduler.log", "SCHEDULER", true, log_level_from_string(log_level));
    if (logger == NULL)
    {
        config_destroy(config);
        return EXIT_FAILURE;
    }

    // Leo los valores del config y los guardamos en nuestras vars
    char *ip_kernel_memory = config_get_required(config, "IP_KERNEL_MEMORY");
    char *port_kernel_memory = config_get_required(config, "PORT_KERNEL_MEMORY");
    char *port_kernel_scheduler = config_get_required(config, "PORT_KERNEL_SCHEDULER");

    // loggeamos para ver que haya leido correctamente
    log_info(logger, "%s", ip_kernel_memory);
    log_info(logger, "%s", port_kernel_memory);
    log_info(logger, "Puerto escucha: %s", port_kernel_scheduler);

    // 1. Conectar a memory
    int conexion = crear_conexion(ip_kernel_memory, port_kernel_memory);
    if (conexion == -1)
    {
        log_error(logger, "No se pudo conectar a Kernel Memory");
        config_destroy(config);
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    // 2. Hacer handshake INMEDIATO
    pthread_t hilo_memoria;
    int *fd_mem = malloc(sizeof(int));
    if (fd_mem == NULL)
    {
        close(conexion);
        config_destroy(config);
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    *fd_mem = conexion;

    if (pthread_create(&hilo_memoria, NULL, conectar_sock, (void *)fd_mem) != 0)
    {
        free(fd_mem);
        close(conexion);
        config_destroy(config);
        log_destroy(logger);
        return EXIT_FAILURE;
    }
    pthread_detach(hilo_memoria);

    // Iniciamos servidor
    int server_fd = iniciar_servidor(port_kernel_scheduler);
    if (server_fd == -1)
    {
        close(conexion);
        config_destroy(config);
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    // Inicializar módulo de largo plazo y crear proceso inicial (PID 0)
    char *path_proceso_inicial = argv[2];

    largo_plazo_init();

    t_PCB *pcb0 = pcb_create(0, 0, path_proceso_inicial);
    if (pcb0 == NULL)
    {
        log_error(logger, "No se pudo crear PCB0");
    }
    else
    {
        log_info(logger, "## (%d) Se crea el proceso - Estado: NEW", pcb0->PID);

        // Pasaje automático a READY
        largo_plazo_ingresar_proceso(pcb0);
    }

    while (1)
    {
        int cliente_fd = esperar_cliente(server_fd);

        if (cliente_fd == -1)
        {
            log_error(logger, "Error al conectar");
        }
        else
        {
            pthread_t hilo_aceptar;

            int *socket_ptr = malloc(sizeof(int));
            if (socket_ptr == NULL)
            {
                close(cliente_fd);
                continue;
            }

            *socket_ptr = cliente_fd;

            if (pthread_create(&hilo_aceptar, NULL, solicitar_io, (void *)socket_ptr) != 0)
            {
                free(socket_ptr);
                close(cliente_fd);
                continue;
            }

            pthread_detach(hilo_aceptar);
        }
    }
}
