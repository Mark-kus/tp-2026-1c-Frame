#include "main.h"

// Recibe el identificador de la CPU en su canal de interrupciones y lo
// asocia al t_cpu_context ya registrado por la conexión de despacho
// (agregar_cpu). Corre en su propio hilo porque puede necesitar reintentar
// la búsqueda: ambas conexiones llegan por hilos distintos, sin orden
// garantizado entre sí.
static void *procesar_conexion_interrupcion(void *fd_ptr)
{
    int cliente_fd = *(int *)fd_ptr;
    free(fd_ptr);

    t_paquete *paquete_id = recibir_paquete_socket(cliente_fd);
    if (paquete_id == NULL || paquete_id->codigo_operacion != OP_IDENTIFICAR_CPU)
    {
        log_error(logger, "No se recibió el identificador de la CPU en el canal de interrupciones");
        eliminar_paquete(paquete_id);
        close(cliente_fd);
        return NULL;
    }

    char *id_cpu = strdup((char *)paquete_id->buffer->stream);
    eliminar_paquete(paquete_id);

    t_cpu_context *cpu = NULL;
    for (int intento = 0; intento < 40 && cpu == NULL; intento++)
    {
        cpu = buscar_cpu_por_id(id_cpu);
        if (cpu == NULL)
            usleep(50000); // 50ms, hasta ~2s en total
    }

    if (cpu == NULL)
    {
        log_error(logger, "No se encontró la CPU %s para asociar su canal de interrupciones", id_cpu);
        free(id_cpu);
        close(cliente_fd);
        return NULL;
    }

    pthread_mutex_lock(&cpu->mutex);
    cpu->fd_interrupciones = cliente_fd;
    pthread_mutex_unlock(&cpu->mutex);

    log_info(logger, "## CPU %s (interrupciones) conectada", cpu->id);

    free(id_cpu);
    return NULL;
    // Lee el OP_IDENTIFICAR_CPU que la CPU manda apenas termina el handshake, por
    // cualquiera de sus dos sockets. Devuelve el id (hay que liberarlo) o NULL.
    static char *recibir_id_cpu(int cliente_fd)
    {
        t_paquete *paquete = recibir_paquete_socket(cliente_fd);
        if (paquete == NULL)
            return NULL;

        if (paquete->codigo_operacion != OP_IDENTIFICAR_CPU ||
            paquete->buffer->size < sizeof(uint32_t))
        {
            log_error(logger, "Se esperaba OP_IDENTIFICAR_CPU y llegó el opcode %d", paquete->codigo_operacion);
            eliminar_paquete(paquete);
            return NULL;
        }

        uint32_t largo;
        memcpy(&largo, paquete->buffer->stream, sizeof(uint32_t));

        if (paquete->buffer->size < sizeof(uint32_t) + largo)
        {
            log_error(logger, "OP_IDENTIFICAR_CPU truncado");
            eliminar_paquete(paquete);
            return NULL;
        }

        char *id = malloc(largo + 1);
        if (id != NULL)
        {
            memcpy(id, (char *)paquete->buffer->stream + sizeof(uint32_t), largo);
            id[largo] = '\0';
        }

        eliminar_paquete(paquete);
        return id;
    }

    static void *atender_interrupciones(void *server_fd_ptr)
    {
        int server_fd = *((int *)server_fd_ptr);
        free(server_fd_ptr);

        while (1)
        {
            int cliente_fd = esperar_cliente(server_fd);
            if (cliente_fd == -1)
                continue;

            role_code rol_cliente;
            if (_procesar_handshake_servidor(cliente_fd, &rol_cliente) == -1)
            {
                log_error(logger, "Handshake de interrupciones fallido; cerrando cliente_fd");
                close(cliente_fd);
                continue;
            }
            if (rol_cliente != ROLE_CPU_INTERRUPT)
            {
                log_warning(logger, "Rol inesperado en puerto de interrupciones: %d", rol_cliente);
                close(cliente_fd);
                continue;
            }

            int *fd_ptr = malloc(sizeof(int));
            if (fd_ptr == NULL)
                // Antes este fd se descartaba: se aceptaba la conexión y se volvía al accept,
                // así que no había forma de mandarle una interrupción a la CPU.
                char *id_cpu = recibir_id_cpu(cliente_fd);
            if (id_cpu == NULL)
            {
                close(cliente_fd);
                continue;
            }
            *fd_ptr = cliente_fd;

            pthread_t hilo;
            if (pthread_create(&hilo, NULL, procesar_conexion_interrupcion, fd_ptr) != 0)
            {
                log_error(logger, "No se pudo crear el hilo para procesar la conexión de interrupciones");
                free(fd_ptr);
                close(cliente_fd);
                continue;
            }
            pthread_detach(hilo);

            registrar_cpu_interrupt(cliente_fd, id_cpu);
            free(id_cpu);
        }

        return NULL;
    }

    // Definir logger como variable global
    t_log *logger;
    t_planificador *planificador;
    t_list *listado_cpus;

    int main(int argc, char *argv[])
    {
        if (argc < 3)
        {
            fprintf(stderr, "Uso: %s <path_archivo_config> <path_proceso_inicial>\n", argv[0]);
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

        logger = log_create("kernel_scheduler.log", "SCHEDULER", true, log_level_from_string(log_level));
        if (logger == NULL)
        {
            config_destroy(config);
            abort();
        }

        // INICIALIZAR PLANIFICADOR
        iniciar_cpus();
        iniciar_io_registro();
        mutex_registro_init();

        planificador = malloc(sizeof(t_planificador));

        *planificador = inicializar_planificador(config);

        // Leo los valores del config y los guardamos en nuestras vars
        char *ip_kernel_memory = config_get_required(config, "IP_KERNEL_MEMORY");
        char *port_kernel_memory = config_get_required(config, "PORT_KERNEL_MEMORY");
        char *port_kernel_scheduler = config_get_required(config, "PORT_KERNEL_SCHEDULER");
        char *port_kernel_scheduler_int = config_get_required(config, "PORT_KERNEL_SCHEDULER_INT");

        // loggeamos para ver que haya leido correctamente
        log_info(logger, "%s", ip_kernel_memory);
        log_info(logger, "%s", port_kernel_memory);
        log_info(logger, "Puerto escucha: %s", port_kernel_scheduler);

        mediano_plazo_init(config);

        // 1. Conectar a memory
        int conexion = crear_conexion(ip_kernel_memory, port_kernel_memory);
        if (conexion == -1)
        {
            log_error(logger, "No se pudo conectar a Kernel Memory");
            config_destroy(config);
            log_destroy(logger);
            abort();
        }

        // 2. Hacer handshake INMEDIATO
        pthread_t hilo_memoria;
        int *fd_mem = malloc(sizeof(int));
        if (fd_mem == NULL)
        {
            close(conexion);
            config_destroy(config);
            log_destroy(logger);
            abort();
        }

        *fd_mem = conexion;

        if (pthread_create(&hilo_memoria, NULL, conectar_sock, (void *)fd_mem) != 0)
        {
            free(fd_mem);
            close(conexion);
            config_destroy(config);
            log_destroy(logger);
            abort();
        }
        pthread_detach(hilo_memoria);

        // Segunda conexión con Kernel Memory, sólo para los avisos que manda por iniciativa
        // propia. Van por acá y no por la conexión de pedidos porque, compartiendo socket,
        // un aviso se lee como si fuera la respuesta al pedido en curso.
        int conexion_eventos = crear_conexion(ip_kernel_memory, port_kernel_memory);
        if (conexion_eventos == -1)
        {
            log_error(logger, "No se pudo abrir el canal de eventos con Kernel Memory");
            config_destroy(config);
            log_destroy(logger);
            abort();
        }

        int *fd_eventos = malloc(sizeof(int));
        if (fd_eventos == NULL)
        {
            close(conexion_eventos);
            abort();
        }
        *fd_eventos = conexion_eventos;

        pthread_t hilo_eventos_memoria;
        if (pthread_create(&hilo_eventos_memoria, NULL, escuchar_eventos_memoria, (void *)fd_eventos) != 0)
        {
            free(fd_eventos);
            close(conexion_eventos);
            abort();
        }
        pthread_detach(hilo_eventos_memoria);

        // Iniciamos servidor
        int server_fd = iniciar_servidor(port_kernel_scheduler);
        if (server_fd == -1)
        {
            close(conexion);
            config_destroy(config);
            log_destroy(logger);
            abort();
        }

        // Inicializar módulo de largo plazo y crear proceso inicial (PID 0)
        char *path_proceso_inicial = argv[2];

        listado_procesos_init();

        // El handshake con Kernel Memory corre en un hilo aparte: hay que esperarlo,
        // porque admitir el proceso implica avisarle a KM y todavía puede no existir
        // la conexión.
        km_cliente_esperar_listo();

        t_PCB *pcb0 = crear_proceso(0, 0, path_proceso_inicial);
        if (pcb0 == NULL)
        {
            log_error(logger, "No se pudo crear PCB0");
            abort();
        }
        else if (!admitir_proceso(pcb0))
        {
            log_error(logger, "No se pudo admitir el proceso inicial (PID 0)");
            abort();
        }

        // Servidor de interrupciones — stub: acepta conexión y la mantiene abierta
        int server_int_fd = iniciar_servidor(port_kernel_scheduler_int);
        if (server_int_fd == -1)
        {
            log_error(logger, "No se pudo iniciar servidor de interrupciones");
            abort();
        }
        log_info(logger, "Servidor de interrupciones listo en puerto %s", port_kernel_scheduler_int);

        int *server_int_fd_ptr = malloc(sizeof(int));
        *server_int_fd_ptr = server_int_fd;
        pthread_t hilo_interrupciones;
        pthread_create(&hilo_interrupciones, NULL, atender_interrupciones, server_int_fd_ptr);
        pthread_detach(hilo_interrupciones);

        // Arrancar el planificador de corto plazo: asigna procesos LISTO a CPUs libres
        pthread_t hilo_planificador;
        pthread_create(&hilo_planificador, NULL, loop_planificador, NULL);
        pthread_detach(hilo_planificador);

        while (1)
        {
            int cliente_fd = esperar_cliente(server_fd);

            if (cliente_fd == -1)
            {
                log_error(logger, "Error al conectar");
                continue;
            }

            // El rol decide el destino de la conexión: una CPU se registra para
            // ser planificada (loop_escuchar_cpu), el resto son módulos de IO.
            role_code rol_cliente;
            if (_procesar_handshake_servidor(cliente_fd, &rol_cliente) == -1)
            {
                log_error(logger, "Handshake de despacho fallido; cerrando cliente_fd");
                close(cliente_fd);
                continue;
            }

            if (rol_cliente == ROLE_CPU)
            {
                // La CPU manda su identificador (argv) una sola vez, justo después
                // del handshake de despacho, para poder loguear con el ID real.
                t_paquete *paquete_id = recibir_paquete_socket(cliente_fd);
                if (paquete_id == NULL || paquete_id->codigo_operacion != OP_IDENTIFICAR_CPU)
                {
                    log_error(logger, "No se recibió el identificador de la CPU tras el handshake");
                    eliminar_paquete(paquete_id);
                    char *id_cpu = recibir_id_cpu(cliente_fd);
                    if (id_cpu == NULL)
                    {
                        close(cliente_fd);
                        continue;
                    }

                    char *id_cpu = strdup((char *)paquete_id->buffer->stream);
                    eliminar_paquete(paquete_id);

                    agregar_cpu(cliente_fd, id_cpu);
                    registrar_cpu_dispatch(cliente_fd, id_cpu);
                    free(id_cpu);
                    continue;
                }

                if (rol_cliente == ROLE_IO_STDIN || rol_cliente == ROLE_IO_STDOUT || rol_cliente == ROLE_IO_SLEEP)
                {
                    // A diferencia de la CPU, un módulo IO nunca manda nada por su
                    // cuenta: solo se registra y queda a la espera de que alguna
                    // syscall lo use directamente sobre este mismo fd, no hace
                    // falta un hilo de escucha dedicado.
                    agregar_io(cliente_fd, rol_cliente);
                    continue;
                }

                log_warning(logger, "Rol inesperado en el puerto de despacho: %d", rol_cliente);
                close(cliente_fd);
            }
        }
