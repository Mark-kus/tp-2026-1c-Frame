#include "main.h"
#include "ciclo_de_instruccion.h"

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

    t_config *configuracion = config_create(path_config);
    if (configuracion == NULL)
        abort();

    char *log_level = config_get_required(configuracion, "LOG_LEVEL");

    char nombre_log[64];
    snprintf(nombre_log, sizeof(nombre_log), "cpu_%s.log", id_cpu);
    logger = log_create(nombre_log, "cpu", true, log_level_from_string(log_level));
    if (logger == NULL)
        abort();

    log_info(logger, "## CPU %s iniciada", id_cpu);

    char *ip_scheduler = config_get_required(configuracion, "IP_KERNEL_SCHEDULER");
    char *ip_memory = config_get_required(configuracion, "IP_KERNEL_MEMORY");
    char *ip_stick = config_get_required(configuracion, "IP_MEMORY_STICK");
    char *puerto_scheduler = config_get_required(configuracion, "PORT_KERNEL_SCHEDULER");
    char *puerto_scheduler_int = config_get_required(configuracion, "PORT_KERNEL_SCHEDULER_INT");
    char *puerto_memory = config_get_required(configuracion, "PORT_KERNEL_MEMORY");
    char *puerto_stick = config_get_required(configuracion, "PORT_MEMORY_STICK");

    int fd_scheduler = crear_conexion(ip_scheduler, puerto_scheduler);
    if (fd_scheduler == -1)
    {
        log_error(logger, "## Error: No se pudo conectar a Kernel Scheduler (despacho)");
        abort();
    }

    int fd_scheduler_int = crear_conexion(ip_scheduler, puerto_scheduler_int);
    if (fd_scheduler_int == -1)
    {
        log_error(logger, "## Error: No se pudo conectar a Kernel Scheduler (interrupciones)");
        abort();
    }

    int fd_memory = crear_conexion(ip_memory, puerto_memory);
    if (fd_memory == -1)
    {
        log_error(logger, "## Error: No se pudo conectar a Kernel Memory");
        abort();
    }

    int fd_stick = crear_conexion(ip_stick, puerto_stick);
    if (fd_stick == -1)
    {
        log_error(logger, "## Error: No se pudo conectar a Memory Stick");
        abort();
    }

    // Handshakes — las conexiones quedan abiertas para el ciclo de instrucción
    if (realizar_handshake_cliente(fd_scheduler) == -1)
    {
        close(fd_scheduler);
        close(fd_scheduler_int);
        close(fd_memory);
        close(fd_stick);
        return EXIT_FAILURE;
    }

    if (realizar_handshake_cliente(fd_scheduler_int) == -1)
    {
        close(fd_scheduler);
        close(fd_scheduler_int);
        close(fd_memory);
        close(fd_stick);
        return EXIT_FAILURE;
    }

    if (realizar_handshake_cliente(fd_memory) == -1)
    {
        close(fd_scheduler);
        close(fd_scheduler_int);
        close(fd_memory);
        close(fd_stick);
        return EXIT_FAILURE;
    }

    if (realizar_handshake_cliente(fd_stick) == -1)
    {
        close(fd_scheduler);
        close(fd_scheduler_int);
        close(fd_memory);
        close(fd_stick);
        return EXIT_FAILURE;
    }

    // Hilo dedicado a escuchar interrupciones del Scheduler
    iniciar_listener_interrupciones(fd_scheduler_int);

    // Ciclo principal: recibir proceso del scheduler y ejecutarlo
    while (1)
    {
        // TODO: recibir PID del Kernel Scheduler
        // TODO Falta implementar solicitar_conteto(fd_memory, pid) para traer el PCB completo al ejecutar el ciclo de instrucción
        t_PCB pcb = {0};

        t_motivo_retorno motivo = ejecutar_ciclo(&pcb, fd_memory, fd_stick);
        (void)motivo; // TODO: usar al guardar contexto y devolver al scheduler
        // guardar_contexto(fd_memory, &pcb);
        // devolver_proceso_al_scheduler(fd_scheduler, &pcb, motivo);
    }

    return EXIT_SUCCESS;
}
