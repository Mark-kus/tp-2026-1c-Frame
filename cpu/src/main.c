#include "main.h"

// Definir logger como variable global
t_log *logger;

int main(int argc, char *argv[])
{
    if (argc < 3)
    {
        fprintf(stderr, "Uso: %s <path_archivo_config> <id_cpu>\n", argv[0]);
        return EXIT_FAILURE;
    }

    char *path_config = argv[1];
    char *id_cpu = argv[2];

    // Definir config y validarlo
    t_config *configuracion = config_create(path_config);
    if (configuracion == NULL)
    {
        abort();
    }

    char *log_level = config_get_required(configuracion, "LOG_LEVEL");

    // Definir logger y validarlo
    logger = log_create("cpu.log", "cpu", true, log_level_from_string(log_level));
    if (logger == NULL)
    {
        abort();
    }

    log_info(logger, "## CPU %s iniciado", id_cpu);

    // Declarar variables para conectarse a Kernel Scheduler, Kernel Memory y Memory Stick(s)
    int
        fd_sock_scheduler,
        fd_sock_memory,
        fd_sock_stick;
    char
        *puerto_scheduler,
        *puerto_memory,
        *puerto_stick,
        *ip_scheduler,
        *ip_memory,
        *ip_stick;

    // Validar y obtener puertos e ips desde el config
    ip_scheduler = config_get_required(configuracion, "IP_KERNEL_SCHEDULER");
    ip_memory = config_get_required(configuracion, "IP_KERNEL_MEMORY");
    ip_stick = config_get_required(configuracion, "IP_MEMORY_STICK");
    puerto_scheduler = config_get_required(configuracion, "PORT_KERNEL_SCHEDULER");
    puerto_memory = config_get_required(configuracion, "PORT_KERNEL_MEMORY");
    puerto_stick = config_get_required(configuracion, "PORT_MEMORY_STICK");

    // Intenta conectarse a las dependencias
    fd_sock_scheduler = crear_conexion(ip_scheduler, puerto_scheduler);
    if (fd_sock_scheduler == -1)
    {
        log_error(logger, "## Error: No se pudo conectar a Kernel Scheduler");
        abort();
    }

    fd_sock_memory = crear_conexion(ip_memory, puerto_memory);
    if (fd_sock_memory == -1)
    {
        log_error(logger, "## Error: No se pudo conectar a Kernel Memory");
        abort();
    }

    fd_sock_stick = crear_conexion(ip_stick, puerto_stick);
    if (fd_sock_stick == -1)
    {
        log_error(logger, "## Error: No se pudo conectar a Memory Stick");
        abort();
    }

    int *fd_sock_scheduler_ptr = malloc(sizeof(int));
    int *fd_sock_memory_ptr = malloc(sizeof(int));
    int *fd_sock_stick_ptr = malloc(sizeof(int));

    if (fd_sock_scheduler_ptr == NULL || fd_sock_memory_ptr == NULL || fd_sock_stick_ptr == NULL)
    {
        abort();
    }

    *fd_sock_scheduler_ptr = fd_sock_scheduler;
    *fd_sock_memory_ptr = fd_sock_memory;
    *fd_sock_stick_ptr = fd_sock_stick;

    // Definir hilos y args para conectarse a cada socket
    pthread_t thread_scheduler, thread_memory, thread_stick;

    // Pasarle las funciones a los hilos y ejecutarlos
    pthread_create(&thread_scheduler, NULL, conectar_sock, fd_sock_scheduler_ptr);
    pthread_detach(thread_scheduler);

    pthread_create(&thread_memory, NULL, conectar_sock, fd_sock_memory_ptr);
    pthread_detach(thread_memory);

    pthread_create(&thread_stick, NULL, conectar_sock, fd_sock_stick_ptr);
    pthread_detach(thread_stick);

    while (1)
    {
    }

    return EXIT_SUCCESS;
}
