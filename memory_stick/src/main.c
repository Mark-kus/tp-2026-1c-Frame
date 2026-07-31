#include "main.h"

t_log *logger;

// Convertir tamanio de str a int

static uint32_t parsear_tamanio(const char *tamanio_str)
{
    errno = 0;
    char *endptr = NULL;
    unsigned long long valor = strtoull(tamanio_str, &endptr, 10);

    if (errno != 0 || endptr == tamanio_str || *endptr != '\0' || valor == 0 || valor > UINT32_MAX)
    {
        return 0;
    }

    return (uint32_t)valor;
}

int main(int argc, char *argv[])
{
    // Configuraciones necesarias para el funcionamiento

    if (argc != 3)
    {
        fprintf(stderr, "Uso: %s [Archivo Config] [Tamanio en Bytes]\n", argv[0]);
        return EXIT_FAILURE;
    }

    char *path_config = argv[1];
    uint32_t tamanio_memoria = parsear_tamanio(argv[2]);
    if (tamanio_memoria == 0)
    {
        fprintf(stderr, "El tamanio de memoria debe ser un entero positivo en bytes\n");
        return EXIT_FAILURE;
    }

    t_config *config = config_create(path_config);
    if (config == NULL)
    {
        fprintf(stderr, "No se pudo cargar el archivo de configuracion: %s\n", path_config);
        return EXIT_FAILURE;
    }

    if (!config_has_property(config, "LOG_LEVEL"))
    {
        fprintf(stderr, "Falta la propiedad obligatoria LOG_LEVEL en el archivo config\n");
        config_destroy(config);
        return EXIT_FAILURE;
    }

    char *log_level = config_get_string_value(config, "LOG_LEVEL");

    // Varios sticks corren a la vez: si comparten archivo de log las líneas se
    // mezclan entre procesos. El nombre se deriva del puerto (único por stick,
    // dos no pueden bindear el mismo), y LOG_FILE lo pisa si está definido.
    // No se libera: vive lo que vive el proceso y así no dependemos de si
    // log_create() se queda con el puntero o lo copia.
    char *log_file;
    if (config_has_property(config, "LOG_FILE"))
        log_file = strdup(config_get_string_value(config, "LOG_FILE"));
    else if (config_has_property(config, "PORT_MEMORY_STICK"))
        log_file = string_from_format("memory_stick_%s.log",
                                      config_get_string_value(config, "PORT_MEMORY_STICK"));
    else
        log_file = strdup("memory_stick.log");

    if (log_file == NULL)
    {
        config_destroy(config);
        return EXIT_FAILURE;
    }

    logger = log_create(log_file, "MEMORY_STICK", true, log_level_from_string(log_level));
    if (logger == NULL)
    {
        config_destroy(config);
        return EXIT_FAILURE;
    }

    char *ip_kernel_memory = config_get_required(config, "IP_KERNEL_MEMORY");
    char *port_kernel_memory = config_get_required(config, "PORT_KERNEL_MEMORY");
    char *port_memory_stick = config_get_required(config, "PORT_MEMORY_STICK");
    char *memory_delay_str = config_get_required(config, "MEMORY_DELAY");

    errno = 0;
    char *endptr_delay = NULL;
    long memory_delay = strtol(memory_delay_str, &endptr_delay, 10);
    if (errno != 0 || endptr_delay == memory_delay_str || *endptr_delay != '\0' || memory_delay < 0 || memory_delay > UINT32_MAX)
    {
        log_error(logger, "MEMORY_DELAY debe ser mayor o igual a 0");
        config_destroy(config);
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    t_memoria_stick *memoria = memoria_stick_crear(tamanio_memoria, (uint32_t)memory_delay);
    if (memoria == NULL)
    {
        config_destroy(config);
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    // Conectarse con KM e informarle tamanio de memoria

    int fd_kernel_memory = crear_conexion(ip_kernel_memory, port_kernel_memory);
    if (fd_kernel_memory == -1)
    {
        log_error(logger, "No se pudo conectar a Kernel Memory");
        memoria_stick_destruir(memoria);
        config_destroy(config);
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    log_info(logger, "## Conectado a Kernel Memory");

    if (_realizar_handshake_cliente(fd_kernel_memory, ROLE_MEMORY_STICK) == -1)
    {
        log_error(logger, "Handshake fallido con Kernel Memory");
        close(fd_kernel_memory);
        memoria_stick_destruir(memoria);
        config_destroy(config);
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    if (notificar_tamanio_a_kernel_memory(fd_kernel_memory, tamanio_memoria,
                                          (uint32_t)strtoul(port_memory_stick, NULL, 10)) != 0)
    {
        close(fd_kernel_memory);
        memoria_stick_destruir(memoria);
        config_destroy(config);
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    // Atender peticiones de KM

    t_atender_args *args = malloc(sizeof(t_atender_args));
    if (args == NULL)
    {
        log_error(logger, "No se pudo reservar argumentos para hilo de Kernel Memory");
        close(fd_kernel_memory);
        memoria_stick_destruir(memoria);
        config_destroy(config);
        log_destroy(logger);
        abort();
        ;
    }

    args->fd = fd_kernel_memory;
    args->memoria = memoria;
    args->requiere_handshake = false; // ya se presentó como cliente en el crear_conexion de arriba

    pthread_t thread_kernel_memory;
    if (pthread_create(&thread_kernel_memory, NULL, atender_sock, args) != 0)
    {
        log_error(logger, "No se pudo crear hilo de atencion para Kernel Memory %d", fd_kernel_memory);
        close(fd_kernel_memory);
        free(args);
        memoria_stick_destruir(memoria);
        config_destroy(config);
        log_destroy(logger);
        abort();
    }
    pthread_detach(thread_kernel_memory);

    // Iniciar servidor para atender CPUs

    int fd_escucha = iniciar_servidor(port_memory_stick);
    if (fd_escucha == -1)
    {
        close(fd_kernel_memory);
        memoria_stick_destruir(memoria);
        config_destroy(config);
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    log_info(logger, "Esperando CPUs");
    while (1)
    {
        int fd_cpu = esperar_cliente(fd_escucha);
        if (fd_cpu == -1)
        {
            continue;
        }

        // El log obligatorio "## CPU <ID CPU> Conectada" lo emite atender_sock() cuando
        // llega OP_IDENTIFICAR_CPU: acá todavía sólo tenemos el fd, que no es el
        // identificador de la CPU y además cambia en cada corrida.
        log_debug(logger, "Conexión entrante de una CPU (fd %d)", fd_cpu);

        t_atender_args *args_cpu = malloc(sizeof(t_atender_args));
        if (args_cpu == NULL)
        {
            log_error(logger, "No se pudo reservar argumentos para hilo de CPU");
            close(fd_cpu);
            continue;
        }

        args_cpu->fd = fd_cpu;
        args_cpu->memoria = memoria;
        args_cpu->requiere_handshake = true;

        pthread_t thread_cpu;
        if (pthread_create(&thread_cpu, NULL, atender_sock, args_cpu) != 0)
        {
            log_error(logger, "No se pudo crear hilo de atencion para CPU %d", fd_cpu);
            close(fd_cpu);
            free(args_cpu);
            continue;
        }

        pthread_detach(thread_cpu);
    }

    close(fd_escucha);
    close(fd_kernel_memory);
    memoria_stick_destruir(memoria);
    config_destroy(config);
    log_destroy(logger);
    return EXIT_SUCCESS;
}
