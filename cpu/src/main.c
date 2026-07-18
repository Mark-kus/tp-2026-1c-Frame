#include "main.h"

t_log *logger;

// Pide a kernel_memory el layout: [TAM_MAX][cantidad_sticks][sizes[]].
// Retorna 0 en éxito y completa *out_tam_max, *out_sizes (malloc'd) y *out_cantidad.
static int solicitar_layout(int fd_memory, uint32_t *out_tam_max, uint32_t **out_sizes, uint32_t *out_cantidad)
{
    // Request sin payload significativo (mandamos un byte cualquiera para respetar el formato)
    uint32_t *dummy = malloc(sizeof(uint32_t));
    if (dummy == NULL)
        return -1;
    *dummy = 0;

    if (enviar_y_eliminar_paquete(fd_memory, OP_MEMORY_LAYOUT_REQUEST, dummy, sizeof(uint32_t)) == -1)
    {
        log_error(logger, "## Error al enviar OP_MEMORY_LAYOUT_REQUEST");
        return -1;
    }

    t_paquete *respuesta = recibir_paquete_socket(fd_memory);
    if (respuesta == NULL || respuesta->codigo_operacion != OP_OK)
    {
        log_error(logger, "## Error al recibir layout de kernel_memory");
        if (respuesta)
            eliminar_paquete(respuesta);
        return -1;
    }

    if (respuesta->buffer->size < sizeof(uint32_t) * 2)
    {
        log_error(logger, "## Payload de layout demasiado chico (%u bytes)", respuesta->buffer->size);
        eliminar_paquete(respuesta);
        return -1;
    }

    char *cursor = respuesta->buffer->stream;
    memcpy(out_tam_max, cursor, sizeof(uint32_t));
    cursor += sizeof(uint32_t);
    memcpy(out_cantidad, cursor, sizeof(uint32_t));
    cursor += sizeof(uint32_t);

    uint32_t bytes_esperados = sizeof(uint32_t) * 2 + (*out_cantidad) * sizeof(uint32_t);
    if (respuesta->buffer->size < bytes_esperados)
    {
        log_error(logger, "## Payload de layout truncado");
        eliminar_paquete(respuesta);
        return -1;
    }

    if (*out_cantidad > 0)
    {
        *out_sizes = malloc((*out_cantidad) * sizeof(uint32_t));
        if (*out_sizes == NULL)
        {
            eliminar_paquete(respuesta);
            return -1;
        }
        memcpy(*out_sizes, cursor, (*out_cantidad) * sizeof(uint32_t));
    }
    else
    {
        *out_sizes = NULL;
    }

    eliminar_paquete(respuesta);
    return 0;
}

// Construye la lista de t_stick_info a partir de los sizes reportados por kernel_memory.
// Calcula inicio_global acumulado (stick 0 arranca en 0, stick 1 en size_0, etc.).
static t_list *construir_stick_info(uint32_t *sizes, uint32_t cantidad)
{
    t_list *lista = list_create();
    if (lista == NULL)
        return NULL;

    uint32_t acumulado = 0;
    for (uint32_t i = 0; i < cantidad; i++)
    {
        t_stick_info *info = malloc(sizeof(t_stick_info));
        if (info == NULL)
        {
            list_destroy_and_destroy_elements(lista, free);
            return NULL;
        }
        info->stick_id = (int)i;
        info->inicio_global = acumulado;
        info->tamano = sizes[i];
        list_add(lista, info);
        acumulado += sizes[i];
    }
    return lista;
}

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
    char *puertos_sticks_csv = config_get_required(configuracion, "PORTS_MEMORY_STICK");

    // Parsear CSV de puertos de sticks
    char **puertos_sticks = string_split(puertos_sticks_csv, ",");
    int cantidad_sticks = 0;
    while (puertos_sticks[cantidad_sticks] != NULL)
        cantidad_sticks++;

    if (cantidad_sticks == 0)
    {
        log_error(logger, "## PORTS_MEMORY_STICK vacío en config");
        abort();
    }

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

    // Handshakes con scheduler y memory antes de tocar sticks
    if (_realizar_handshake_cliente(fd_scheduler, ROLE_CPU) == -1 ||
        _realizar_handshake_cliente(fd_scheduler_int, ROLE_CPU_INTERRUPT) == -1 ||
        _realizar_handshake_cliente(fd_memory, ROLE_CPU) == -1)
    {
        log_error(logger, "## Error en handshake con scheduler/memory");
        abort();
    }

    // El Scheduler ve dos conexiones separadas (despacho e interrupciones) y no tiene
    // forma de saber que son de la misma CPU: se manda el identificador por ambas
    // para que las pueda aparear.
    if (identificarse_ante_scheduler(fd_scheduler, id_cpu) == -1 ||
        identificarse_ante_scheduler(fd_scheduler_int, id_cpu) == -1)
    {
        log_error(logger, "## Error identificándose ante el Scheduler");
        abort();
    }

    // Pedirle a kernel_memory el layout (TAM_MAX_SEGMENTO + sizes de sticks)
    uint32_t tam_max_segmento = 0;
    uint32_t *sizes_sticks = NULL;
    uint32_t cantidad_sticks_km = 0;
    if (solicitar_layout(fd_memory, &tam_max_segmento, &sizes_sticks, &cantidad_sticks_km) == -1)
    {
        log_error(logger, "## No se pudo obtener el layout de memoria");
        abort();
    }

    if (cantidad_sticks_km != (uint32_t)cantidad_sticks)
    {
        log_error(logger, "## Mismatch: cpu.config lista %d sticks pero kernel_memory reporta %u registrados",
                  cantidad_sticks, cantidad_sticks_km);
        abort();
    }

    log_info(logger, "## Layout recibido: TAM_MAX_SEGMENTO=%u, sticks=%u", tam_max_segmento, cantidad_sticks_km);

    // Inicializar MMU con los sticks
    t_list *sticks_info = construir_stick_info(sizes_sticks, cantidad_sticks_km);
    free(sizes_sticks);
    if (sticks_info == NULL)
    {
        log_error(logger, "## No se pudo construir info de sticks");
        abort();
    }
    mmu_init(sticks_info, tam_max_segmento);

    // Conectar a cada stick usando los puertos de la config
    int *fds_sticks = malloc(cantidad_sticks * sizeof(int));
    if (fds_sticks == NULL)
        abort();

    for (int i = 0; i < cantidad_sticks; i++)
    {
        fds_sticks[i] = crear_conexion(ip_stick, puertos_sticks[i]);
        if (fds_sticks[i] == -1)
        {
            log_error(logger, "## Error: No se pudo conectar al Memory Stick %d (puerto %s)", i, puertos_sticks[i]);
            abort();
        }
        if (_realizar_handshake_cliente(fds_sticks[i], ROLE_CPU) == -1)
        {
            log_error(logger, "## Handshake fallido con Memory Stick %d", i);
            abort();
        }
        log_info(logger, "## Conectado a Memory Stick %d (puerto %s)", i, puertos_sticks[i]);
    }

    string_array_destroy(puertos_sticks);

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

        // Se descartan interrupciones viejas y se declara cuál es el proceso actual,
        // para que una interrupción atrasada no le caiga a este proceso.
        interrupt_drenar();
        interrupt_set_pid_actual(pid);

        t_motivo_retorno motivo = ejecutar_ciclo(&pcb, fd_memory, fds_sticks, cantidad_sticks, fd_scheduler);

        interrupt_clear_pid_actual();

        // MOTIVO_ERROR: falla de comunicación. No se puede guardar el contexto (justamente
        // falló la comunicación), pero SÍ hay que avisarle al Scheduler: si esta CPU se
        // apaga en silencio, el proceso queda en EXEC para siempre y nadie lo saca.
        if (motivo == MOTIVO_ERROR)
        {
            devolver_proceso_al_scheduler(fd_scheduler, pcb.PID, MOTIVO_ERROR);
            if (pcb.tabla_segmentos.entradas)
                free(pcb.tabla_segmentos.entradas);
            break;
        }

        // MOTIVO_SYSCALL: procesar_syscall ya guardó el contexto y devolvió el
        // proceso al Scheduler (OP_SYSCALL); no repetir el guardado ni el aviso.
        if (motivo != MOTIVO_SYSCALL)
        {
            if (guardar_contexto(fd_memory, &pcb) == -1)
            {
                log_error(logger, "## PID: %u - Error al guardar contexto, abortando", pcb.PID);
                if (pcb.tabla_segmentos.entradas)
                    free(pcb.tabla_segmentos.entradas);
                break;
            }

            devolver_proceso_al_scheduler(fd_scheduler, pcb.PID, motivo);
        }

        if (pcb.tabla_segmentos.entradas)
            free(pcb.tabla_segmentos.entradas);
    }

    // Cleanup
    for (int i = 0; i < cantidad_sticks; i++)
        close(fds_sticks[i]);
    free(fds_sticks);
    close(fd_memory);
    close(fd_scheduler);
    close(fd_scheduler_int);
    mmu_destroy();
    log_destroy(logger);
    config_destroy(configuracion);

    return EXIT_SUCCESS;
}
