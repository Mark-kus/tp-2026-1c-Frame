#include "main.h"
#include "gestor_contexto.h"

// Definir logger como variable global
t_log *logger;
t_list *tabla_de_sticks;
t_list *tabla_de_segmentos;
int fd_scheduler = -1;
uint32_t TAM_MAX_SEGMENTO = 0;
t_algoritmo ALLOCATION_STRATEGY;
uint32_t INSTRUCTION_DELAY = 0;
uint32_t COMPACTION_DELAY = 0;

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
    TAM_MAX_SEGMENTO = (uint32_t)strtoul(segment_max_str, NULL, 10);

    // Retardos que simulan el costo del acceso a memoria. Estaban en el archivo de
    // configuración pero no se leían ni se aplicaban en ningún lado.
    char *instruction_delay_str = config_get_required(config, "INSTRUCTION_DELAY");
    INSTRUCTION_DELAY = (uint32_t)strtoul(instruction_delay_str, NULL, 10);

    char *compaction_delay_str = config_get_required(config, "COMPACTION_DELAY");
    COMPACTION_DELAY = (uint32_t)strtoul(compaction_delay_str, NULL, 10);

    // Asignamos el enum ALLOCATION_STRATEGY según la configuración
    char *config_algoritmo;
    config_algoritmo = config_get_required(config, "ALLOCATION_STRATEGY");
    if (strcmp(config_algoritmo, "BEST") == 0)
    {
        ALLOCATION_STRATEGY = BEST;
    }
    else if (strcmp(config_algoritmo, "WORST") == 0)
    {
        ALLOCATION_STRATEGY = WORST;
    }
    else
    {
        log_error(logger, "ALLOCATION_STRATEGY inválido en la configuración: %s", config_algoritmo);
        config_destroy(config);
        log_destroy(logger);
        abort();
    }

    gestor_instrucciones_init(scripts_basepath);
    gestor_contexto_init();
    log_info(logger, "Scripts basepath configurado: %s", scripts_basepath);

    inicializar_semaforos();
    tabla_de_sticks = inicializar_tabla_sticks();
    // Una sola vez: la llamada estaba duplicada. Además de perder la lista de la segunda
    // llamada, volvía a hacer pthread_mutex_init() sobre mutex_tabla_segmentos, que sobre
    // un mutex ya inicializado es comportamiento indefinido.
    tabla_de_segmentos = inicializar_tabla_segmentos();
    gestor_swap_init();
    gestor_suspension_init();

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

    while (1)
    {
        pthread_t thread;
        int *fd_conexion_ptr = malloc(sizeof(int));
        if (fd_conexion_ptr == NULL)
        {
            continue;
        }

        char ip_cliente[INET_ADDRSTRLEN];
        uint16_t puerto_cliente;

        *fd_conexion_ptr = esperar_cliente_info(fd_escucha, ip_cliente, &puerto_cliente);
        if (*fd_conexion_ptr == -1)
        {
            free(fd_conexion_ptr);
            continue;
        }

        role_code rol_cliente;
        if (_procesar_handshake_servidor(*fd_conexion_ptr, &rol_cliente) == -1)
        {
            close(*fd_conexion_ptr);
            free(fd_conexion_ptr);
            continue;
        }

        void *(*handler)(void *) = NULL;
        void *thread_args = NULL;

        switch (rol_cliente)
        {
        case ROLE_CPU:
            log_info(logger, "Cliente conectado: CPU");
            handler = atender_cpu;
            thread_args = fd_conexion_ptr;
            break;

        case ROLE_KERNEL_SCHEDULER:
            // Log obligatorio. Se emite sobre la conexión de pedidos y no sobre la de
            // eventos porque es la que el enunciado modela como "la" conexión del
            // Scheduler; la de eventos es un agregado nuestro.
            log_info(logger, "## Kernel Scheduler Conectado - FD del socket: %d", *fd_conexion_ptr);

            // Esta conexión es sólo request/response. Los avisos espontáneos van por
            // ROLE_KERNEL_SCHEDULER_EVENTOS: si salieran por acá, el Scheduler los
            // leería creyendo que son la respuesta al pedido que tiene en curso.
            handler = atender_scheduler;
            thread_args = fd_conexion_ptr;
            break;

        case ROLE_KERNEL_SCHEDULER_EVENTOS:
            log_info(logger, "Cliente conectado: Scheduler (eventos)");

            wait_fd_scheduler();
            fd_scheduler = *fd_conexion_ptr;
            signal_fd_scheduler();

            handler = atender_scheduler_eventos;
            thread_args = fd_conexion_ptr;
            break;

        case ROLE_MEMORY_STICK:
        {
            log_info(logger, "Cliente conectado: Stick");
            handler = atender_stick;

            t_stick_args *args = malloc(sizeof(t_stick_args));
            if (args == NULL)
            {
                log_error(logger, "No se pudo reservar memoria para los argumentos del stick");
                close(*fd_conexion_ptr);
                free(fd_conexion_ptr);
                continue;
            }

            args->fd = *fd_conexion_ptr;
            strcpy(args->ip, ip_cliente);
            args->puerto = puerto_cliente;

            free(fd_conexion_ptr);

            thread_args = args;
            break;
        }

        case ROLE_SWAP:
            log_info(logger, "Cliente conectado: Swap");
            handler = atender_swap;
            thread_args = fd_conexion_ptr;
            break;

        default:
            log_warning(logger, "Se rechazó una conexión con rol desconocido (%d)", rol_cliente);
            close(*fd_conexion_ptr);
            free(fd_conexion_ptr);
            continue;
        }

        if (pthread_create(&thread, NULL, handler, thread_args) != 0)
        {
            log_error(logger, "No se pudo crear el hilo para el rol %d", rol_cliente);

            if (rol_cliente == ROLE_MEMORY_STICK)
            {
                t_stick_args *args = thread_args;
                close(args->fd);
                free(args);
            }
            else
            {
                close(*fd_conexion_ptr);
                free(fd_conexion_ptr);
            }

            continue;
        }

        pthread_detach(thread);
    }

    close(fd_escucha);
    gestor_instrucciones_destroy();
    gestor_contexto_destroy();
    config_destroy(config);
    log_destroy(logger);
    logger = NULL;

    return EXIT_SUCCESS;
}