#include "main.h"

t_log *logger;

typedef struct
{
    uint32_t tamanio;
    uint32_t puerto;
    char *ip;
} t_stick_remoto;

static int fd_memory_global = -1;

static const char *id_cpu_global = NULL;

static void destruir_stick_remoto(void *ptr)
{
    t_stick_remoto *remoto = ptr;
    free(remoto->ip);
    free(remoto);
}

static t_list *solicitar_layout(int fd_memory, uint32_t *out_tam_max)
{
    uint32_t *dummy = malloc(sizeof(uint32_t));
    if (dummy == NULL)
        return NULL;
    *dummy = 0;

    if (enviar_y_eliminar_paquete(fd_memory, OP_MEMORY_LAYOUT_REQUEST, dummy, sizeof(uint32_t)) == -1)
    {
        log_error(logger, "## Error al enviar OP_MEMORY_LAYOUT_REQUEST");
        return NULL;
    }

    t_paquete *respuesta = recibir_paquete_socket(fd_memory);
    if (respuesta == NULL || respuesta->codigo_operacion != OP_OK)
    {
        log_error(logger, "## Error al recibir layout de kernel_memory");
        if (respuesta)
            eliminar_paquete(respuesta);
        return NULL;
    }

    char *cursor = respuesta->buffer->stream;
    uint32_t restante = respuesta->buffer->size;

    if (restante < sizeof(uint32_t) * 2)
    {
        log_error(logger, "## Payload de layout demasiado chico (%u bytes)", restante);
        eliminar_paquete(respuesta);
        return NULL;
    }

    uint32_t cantidad = 0;
    memcpy(out_tam_max, cursor, sizeof(uint32_t));
    cursor += sizeof(uint32_t);
    memcpy(&cantidad, cursor, sizeof(uint32_t));
    cursor += sizeof(uint32_t);
    restante -= sizeof(uint32_t) * 2;

    t_list *remotos = list_create();

    for (uint32_t i = 0; i < cantidad; i++)
    {
        uint32_t tamanio, puerto, largo_ip;

        if (restante < sizeof(uint32_t) * 3)
        {
            log_error(logger, "## Payload de layout truncado en el stick %u", i);
            list_destroy_and_destroy_elements(remotos, destruir_stick_remoto);
            eliminar_paquete(respuesta);
            return NULL;
        }

        memcpy(&tamanio, cursor, sizeof(uint32_t));
        cursor += sizeof(uint32_t);
        memcpy(&puerto, cursor, sizeof(uint32_t));
        cursor += sizeof(uint32_t);
        memcpy(&largo_ip, cursor, sizeof(uint32_t));
        cursor += sizeof(uint32_t);
        restante -= sizeof(uint32_t) * 3;

        if (restante < largo_ip)
        {
            log_error(logger, "## IP truncada en el layout del stick %u", i);
            list_destroy_and_destroy_elements(remotos, destruir_stick_remoto);
            eliminar_paquete(respuesta);
            return NULL;
        }

        t_stick_remoto *remoto = malloc(sizeof(t_stick_remoto));
        remoto->tamanio = tamanio;
        remoto->puerto = puerto;
        remoto->ip = malloc(largo_ip + 1);
        memcpy(remoto->ip, cursor, largo_ip);
        remoto->ip[largo_ip] = '\0';
        cursor += largo_ip;
        restante -= largo_ip;

        list_add(remotos, remoto);
    }

    eliminar_paquete(respuesta);
    return remotos;
}

static t_list *construir_layout(t_list *remotos)
{
    t_list *lista = list_create();
    uint32_t acumulado = 0;

    for (int i = 0; i < list_size(remotos); i++)
    {
        t_stick_remoto *remoto = list_get(remotos, i);

        int fd = mmu_fd_de_stick(i);
        if (fd < 0)
        {
            char puerto_str[16];
            snprintf(puerto_str, sizeof(puerto_str), "%u", remoto->puerto);

            fd = crear_conexion(remoto->ip, puerto_str);
            if (fd == -1)
            {
                log_error(logger, "## No se pudo conectar al Memory Stick %d (%s:%u)",
                          i, remoto->ip, remoto->puerto);
                list_destroy_and_destroy_elements(lista, free);
                return NULL;
            }

            if (_realizar_handshake_cliente(fd, ROLE_CPU) == -1)
            {
                log_error(logger, "## Handshake fallido con el Memory Stick %d (%s:%u)",
                          i, remoto->ip, remoto->puerto);
                close(fd);
                list_destroy_and_destroy_elements(lista, free);
                return NULL;
            }

            identificarse_como_cpu(fd, id_cpu_global);

            log_info(logger, "## Conectado al Memory Stick %d (%s:%u, %u bytes)",
                     i, remoto->ip, remoto->puerto, remoto->tamanio);
        }

        t_stick_info *info = malloc(sizeof(t_stick_info));
        info->stick_id = i;
        info->fd = fd;
        info->inicio_global = acumulado;
        info->tamano = remoto->tamanio;
        list_add(lista, info);

        acumulado += remoto->tamanio;
    }

    return lista;
}

static bool refrescar_layout(void)
{
    uint32_t tam_max = 0;
    t_list *remotos = solicitar_layout(fd_memory_global, &tam_max);
    if (remotos == NULL)
        return false;

    int conocidos = mmu_cantidad_sticks();
    int reportados = list_size(remotos);

    if (reportados == conocidos)
    {
        list_destroy_and_destroy_elements(remotos, destruir_stick_remoto);
        return false;
    }

    if (reportados < conocidos)
    {

        log_warning(logger, "## Kernel Memory reporta menos sticks (%d) de los que conocíamos (%d); no se actualiza el layout",
                    reportados, conocidos);
        list_destroy_and_destroy_elements(remotos, destruir_stick_remoto);
        return false;
    }

    t_list *layout = construir_layout(remotos);
    list_destroy_and_destroy_elements(remotos, destruir_stick_remoto);

    if (layout == NULL)
        return false;

    mmu_actualizar_sticks(layout);
    return true;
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
    id_cpu_global = id_cpu;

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
    char *puerto_scheduler = config_get_required(configuracion, "PORT_KERNEL_SCHEDULER");
    char *puerto_scheduler_int = config_get_required(configuracion, "PORT_KERNEL_SCHEDULER_INT");
    char *puerto_memory = config_get_required(configuracion, "PORT_KERNEL_MEMORY");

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

    if (_realizar_handshake_cliente(fd_scheduler, ROLE_CPU) == -1 ||
        _realizar_handshake_cliente(fd_scheduler_int, ROLE_CPU_INTERRUPT) == -1 ||
        _realizar_handshake_cliente(fd_memory, ROLE_CPU) == -1)
    {
        log_error(logger, "## Error en handshake con scheduler/memory");
        abort();
    }

    if (identificarse_como_cpu(fd_scheduler, id_cpu) == -1 ||
        identificarse_como_cpu(fd_scheduler_int, id_cpu) == -1)
    {
        log_error(logger, "## Error identificándose ante el Scheduler");
        abort();
    }

    if (identificarse_como_cpu(fd_memory, id_cpu) == -1)
    {
        log_error(logger, "## Error identificándose ante Kernel Memory");
        abort();
    }

    fd_memory_global = fd_memory;

    uint32_t tam_max_segmento = 0;
    t_list *remotos = solicitar_layout(fd_memory, &tam_max_segmento);
    if (remotos == NULL)
    {
        log_error(logger, "## No se pudo obtener el layout de memoria");
        abort();
    }

    log_info(logger, "## Layout recibido: TAM_MAX_SEGMENTO=%u, sticks=%d", tam_max_segmento, list_size(remotos));

    mmu_init(list_create(), tam_max_segmento);

    t_list *sticks_info = construir_layout(remotos);
    list_destroy_and_destroy_elements(remotos, destruir_stick_remoto);

    if (sticks_info == NULL)
    {
        log_error(logger, "## No se pudo conectar a los Memory Sticks del layout inicial");
        abort();
    }

    mmu_actualizar_sticks(sticks_info);

    mmu_set_refresco_layout(refrescar_layout);

    iniciar_listener_interrupciones(fd_scheduler_int);

    while (1)
    {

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

        interrupt_drenar();
        interrupt_set_pid_actual(pid);

        t_motivo_retorno motivo = ejecutar_ciclo(&pcb, fd_memory, fd_scheduler);

        interrupt_clear_pid_actual();

        if (motivo == MOTIVO_ERROR)
        {
            devolver_proceso_al_scheduler(fd_scheduler, pcb.PID, MOTIVO_ERROR);
            if (pcb.tabla_segmentos.entradas)
                free(pcb.tabla_segmentos.entradas);
            break;
        }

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

    close(fd_memory);
    close(fd_scheduler);
    close(fd_scheduler_int);
    mmu_destroy();
    log_destroy(logger);
    config_destroy(configuracion);

    return EXIT_SUCCESS;
}
