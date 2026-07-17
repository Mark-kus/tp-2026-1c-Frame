#include "main.h"

t_log *logger;

int main(int argc, char *argv[])
{
    if (argc < 3)
    {
        fprintf(stderr, "Uso: %s <path_archivo_config> <id_cpu>\n", argv[0]);
        abort();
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
        abort();
    }

    if (realizar_handshake_cliente(fd_scheduler_int) == -1)
    {
        close(fd_scheduler);
        close(fd_scheduler_int);
        close(fd_memory);
        close(fd_stick);
        abort();
    }

    if (realizar_handshake_cliente(fd_memory) == -1)
    {
        close(fd_scheduler);
        close(fd_scheduler_int);
        close(fd_memory);
        close(fd_stick);
        abort();
    }

    if (realizar_handshake_cliente(fd_stick) == -1)
    {
        close(fd_scheduler);
        close(fd_scheduler_int);
        close(fd_memory);
        close(fd_stick);
        abort();
    }

    // Hilo dedicado a escuchar interrupciones del Scheduler
    iniciar_listener_interrupciones(fd_scheduler_int);

    // Ciclo principal: recibir proceso del scheduler y ejecutarlo
    while (1)
    {
        // 1. Recibir PID del Kernel Scheduler
        t_paquete *paquete = recibir_paquete_socket(fd_scheduler);
        if (paquete == NULL)
        {
            log_error(logger, "Error recibiendo paquete del scheduler");
            break;
        }

        if (paquete->codigo_operacion != EXECUTE_PROCESS)
        {
            log_error(logger, "Operación inesperada del scheduler: %d", paquete->codigo_operacion);
            eliminar_paquete(paquete);
            continue;
        }

        uint32_t pid;
        memcpy(&pid, paquete->buffer->stream, sizeof(uint32_t));
        eliminar_paquete(paquete);

        // 2. Confirmar al scheduler que el proceso está corriendo
        uint32_t *stream_respuesta = malloc(sizeof(uint32_t));
        if (stream_respuesta == NULL)
        {
            log_error(logger, "Error al alocar memoria para respuesta CPU_RUNING");
            break;
        }
        *stream_respuesta = pid;

        if (enviar_y_eliminar_paquete(fd_scheduler, CPU_RUNING, stream_respuesta, sizeof(uint32_t)) == -1)
        {
            log_error(logger, "Error enviando CPU_RUNING al scheduler");
            break;
        }

        log_info(logger, "## PID: %u - Proceso recibido, iniciando ejecución", pid);

        t_PCB pcb = {0};
        pcb.PID = pid;

        if (solicitar_contexto(fd_memory, pid, &pcb) == -1)
        {
            log_error(logger, "## PID: %u - No se pudo obtener contexto de kernel_memory", pid);
            break;
        }

        t_motivo_retorno motivo = ejecutar_ciclo(&pcb, fd_memory, fd_stick, fd_scheduler);
        // MOTIVO_SYSCALL: procesar_syscall ya guardó el contexto y devolvió el
        // proceso al Scheduler. MOTIVO_ERROR: falla de comunicación, no hay nada
        // que devolver. MOTIVO_QUANTUM: guardado de contexto + aviso al
        // Scheduler pendiente (fuera de este alcance).
        if (motivo == MOTIVO_ERROR)
            break;
    }

    return EXIT_SUCCESS;
}
