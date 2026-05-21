#include "main.h"
#include "fetch.h"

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

    char *ip_scheduler   = config_get_required(configuracion, "IP_KERNEL_SCHEDULER");
    char *ip_memory      = config_get_required(configuracion, "IP_KERNEL_MEMORY");
    char *ip_stick       = config_get_required(configuracion, "IP_MEMORY_STICK");
    char *puerto_scheduler = config_get_required(configuracion, "PORT_KERNEL_SCHEDULER");
    char *puerto_memory    = config_get_required(configuracion, "PORT_KERNEL_MEMORY");
    char *puerto_stick     = config_get_required(configuracion, "PORT_MEMORY_STICK");

    int fd_scheduler = crear_conexion(ip_scheduler, puerto_scheduler);
    if (fd_scheduler == -1) {
        log_error(logger, "## Error: No se pudo conectar a Kernel Scheduler");
        abort();
    }

    int fd_memory = crear_conexion(ip_memory, puerto_memory);
    if (fd_memory == -1) {
        log_error(logger, "## Error: No se pudo conectar a Kernel Memory");
        abort();
    }

    int fd_stick = crear_conexion(ip_stick, puerto_stick);
    if (fd_stick == -1) {
        log_error(logger, "## Error: No se pudo conectar a Memory Stick");
        abort();
    }

    // Handshakes — las conexiones quedan abiertas para el ciclo de instrucción
    realizar_handshake_cliente(fd_scheduler);
    realizar_handshake_cliente(fd_memory);
    realizar_handshake_cliente(fd_stick);

    // Ciclo principal: recibir proceso del scheduler y ejecutarlo
    while (1) {
        // TODO: recibir PCB del Kernel Scheduler (a implementar junto con el módulo scheduler)
        // t_PCB pcb = recibir_pcb_del_scheduler(fd_scheduler);
        t_PCB pcb = {0}; // placeholder hasta tener el protocolo scheduler-CPU

        uint32_t pc_antes;
        do {
            // FETCH: solicitar instrucción al Kernel Memory
            char *instruccion_str = fetch(fd_memory, pcb.PID, pcb.registros.PC);
            if (instruccion_str == NULL) {
                log_error(logger, "## PID: %u - Error en FETCH, abortando ciclo", pcb.PID);
                break;
            }

            // DECODE: parsear el string de instrucción
            t_instruccion_decodificada instruccion = decode(instruccion_str);
            free(instruccion_str);

            // EXECUTE: ejecutar la instrucción
            pc_antes = pcb.registros.PC;
            execute(instruccion, &pcb);
            liberar_argumentos(instruccion.argumentos, instruccion.cantidad_argumentos);

            // Incrementar PC solo si EXECUTE no lo modificó (ej. JNZ)
            if (pcb.registros.PC == pc_antes)
                pcb.registros.PC++;

            // TODO: CHECK INTERRUPT — verificar si el scheduler envió una interrupción
            // motivo = check_interrupt(fd_scheduler, &pcb);

        } while (1); // la condición de salida la definirá check_interrupt

        // TODO: guardar contexto en Kernel Memory y devolver proceso al scheduler
        // guardar_contexto(fd_memory, &pcb);
        // devolver_proceso_al_scheduler(fd_scheduler, &pcb, motivo);
    }

    return EXIT_SUCCESS;
}
