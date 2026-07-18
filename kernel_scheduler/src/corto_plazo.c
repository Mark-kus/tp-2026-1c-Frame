#include "corto_plazo.h"
#include "syscalls.h"
#include <unistd.h>

//==========================================================================================
// FUNCIONES DE PLANIFICACION
//==========================================================================================

t_planificador inicializar_planificador(t_config *config)
{
    char *algoritmo_str = config_get_string_value(config, "PLANIFICATION_ALGORITHM");

    if(algoritmo_str == NULL)
    {
        log_error(logger, "Algoritmo de planificación no reconocido: %s", algoritmo_str);
        abort();
    }
    else if(strcmp(algoritmo_str, "FIFO") == 0){
        return inicializar_fifo(config);
    }
    else if(strcmp(algoritmo_str, "RR") == 0){
        return inicializar_rr(config);
    }
    else if(strcmp(algoritmo_str, "CMN") == 0){
        return inicializar_cmn(config);
    }
    else{
        log_error(logger, "Algoritmo de planificación no reconocido: %s", algoritmo_str);
        abort();
    }
}

// Arma el paquete con el PID de pcb, lo envia por fd_conexion_cpu con el opcode indicado
// y devuelve la respuesta de la CPU (sin validar). retorna NULL si no se pudo ni enviar.
static t_paquete *enviar_pid_y_recibir_respuesta(int fd_conexion_cpu, t_PCB *pcb, op_code opcode_envio)
{
    uint32_t size = sizeof(uint32_t);
    void *stream = malloc(size);
    if (stream == NULL)
        return NULL;

    memcpy(stream, &pcb->PID, sizeof(uint32_t));

    if (enviar_y_eliminar_paquete(fd_conexion_cpu, opcode_envio, stream, size) == -1)
    {
        log_error(logger, "Error enviando PID");
        return NULL;
    }

    return recibir_paquete_socket(fd_conexion_cpu);
}

// Valida que la respuesta exista, tenga el tamaño esperado y que el PID coincida con el
// del pcb. No valida el opcode: lo usan tanto quienes esperan un opcode fijo como quienes
// aceptan varios.
static bool validar_tamano_y_pid(t_paquete *respuesta, t_PCB *pcb)
{
    if (respuesta == NULL)
    {
        log_error(logger, "Error recibiendo respuesta de la CPU");
        return false;
    }

    // OP_SYSCALL trae [PID][nombre][argumentos], mas grande que un PID solo;
    // el resto de los opcodes de este canal siguen siendo [PID] a secas, asi
    // que alcanza con pedir "al menos" el tamaño de un PID.
    if (respuesta->buffer->size < sizeof(uint32_t))
    {
        log_error(logger, "Tamaño de respuesta inválido");
        return false;
    }

    uint32_t pid_respuesta = *(uint32_t *)respuesta->buffer->stream;
    if (pid_respuesta != pcb->PID)
    {
        log_error(logger, "Error: PID de respuesta no coincide con el PID del proceso");
        return false;
    }

    return true;
}

// Ademas de tamaño y PID, exige que la respuesta tenga exactamente el opcode esperado.
// Para usar cuando se espera una única respuesta posible (a diferencia del loop de la CPU,
// que puede recibir CPU_RUNING, CPU_FINISH o CHECK_INTERRUPT en cualquier momento).
static bool validar_respuesta_cpu(t_paquete *respuesta, t_PCB *pcb, op_code opcode_esperado)
{
    if (!validar_tamano_y_pid(respuesta, pcb))
        return false;

    if (respuesta->codigo_operacion != opcode_esperado)
    {
        log_error(logger, "Error: opcode de respuesta inesperado de la CPU");
        return false;
    }

    return true;
}

void enviar_proceso_a_ejecutar(int fd_conexion_cpu, t_PCB *pcb)
{
    t_paquete *respuesta = enviar_pid_y_recibir_respuesta(fd_conexion_cpu, pcb, EXECUTE_PROCESS);

    if (!validar_respuesta_cpu(respuesta, pcb, CPU_RUNING))
    {
        eliminar_paquete(respuesta);
        return;
    }

    eliminar_paquete(respuesta);

    // pcb ya fue sacado de LISTO por tomar_proximo_listo() solo falta
    // insertarlo en EJECUTANDO, por eso se usa mover_a_estado() 
    mover_a_estado(pcb, EJECUTANDO);
}

void enviar_interupcion_a_proceso(t_cpu_context *cpu, t_PCB *pcb)
{
    pthread_mutex_lock(&cpu->mutex);
    int fd_interrupciones = cpu->fd_interrupciones;
    pthread_mutex_unlock(&cpu->mutex);

    if (fd_interrupciones == -1)
    {
        log_error(logger, "## (%d) No se pudo interrumpir: la CPU no tiene canal de interrupciones asociado", pcb->PID);
        return;
    }

    uint32_t size = sizeof(uint32_t);
    void *stream = malloc(size);
    if (stream == NULL)
        return;
    memcpy(stream, &pcb->PID, sizeof(uint32_t));

    if (enviar_y_eliminar_paquete(fd_interrupciones, OP_INTERRUPCION, stream, size) == -1)
    {
        log_error(logger, "## (%d) Error al enviar interrupción a la CPU", pcb->PID);
    }

    // No se cambia el estado ni se libera la CPU acá: la CPU sigue con su
    // instrucción actual, y recién cuando reporte CHECK_INTERRUPT por su
    // cuenta en el canal de despacho, loop_escuchar_cpu hace ambas cosas de
    // forma asíncrona.
}

t_PCB *proceso_de_menor_prioridad(t_PCB *pcb_entrante)
{
    t_list *lista_ejecutando = obtener_lista_por_estado(EJECUTANDO);
    t_PCB *peor_priorizado = NULL;

    for (int i = 0; i < list_size(lista_ejecutando); i++)
    {
        t_PCB *proceso = list_get(lista_ejecutando, i);

        bool es_peor_que_el_entrante = proceso->prioridad_heredada > pcb_entrante->prioridad_heredada;
        bool es_el_peor_hasta_ahora = peor_priorizado == NULL || proceso->prioridad_heredada > peor_priorizado->prioridad_heredada;

        if (es_peor_que_el_entrante && es_el_peor_hasta_ahora)
            peor_priorizado = proceso;
    }

    return peor_priorizado;
}

void desalojar_proceso(t_PCB *pcb_entrante)
{
    bool desalojo_aplica = planificador->algoritmo_actual == CMN &&
                            planificador->configuracion_algoritmo.cmn.desalojo_habilitado;

    if (!desalojo_aplica)
        return;

    t_PCB *victima = proceso_de_menor_prioridad(pcb_entrante);
    if (victima == NULL)
        return;

    log_info(
        logger,
        "## (%d) Prioridad: %d - Desalojado por cola más prioritaria por el proceso %d con prioridad %d",
        victima->PID, victima->prioridad_heredada, pcb_entrante->PID, pcb_entrante->prioridad_heredada);

    cambiar_estado(victima, LISTO);

    // Todavia falta avisarle a la CPU fisica que deje de ejecutar a la victima (ver TODO).
    interrumpir_proceso_en_cpu(victima);
}

void interrumpir_proceso_en_cpu(t_PCB *victima)
{
    if (listado_cpus == NULL)
        return;

    for (int i = 0; i < list_size(listado_cpus); i++)
    {
        t_cpu_context *cpu = list_get(listado_cpus, i);

        pthread_mutex_lock(&cpu->mutex);
        bool es_la_cpu = (cpu->pcb != NULL && cpu->pcb->PID == victima->PID);
        pthread_mutex_unlock(&cpu->mutex);

        if (es_la_cpu)
        {
            enviar_interupcion_a_proceso(cpu, victima);
            return;
        }
    }

    log_warning(logger, "## (%d) No se encontró la CPU que lo está ejecutando para desalojarlo", victima->PID);
}

static void *hilo_desalojo_cmn(void *arg)
{
    t_PCB *pcb_entrante = arg;
    desalojar_proceso(pcb_entrante);
    return NULL;
}

void lanzar_chequeo_desalojo_cmn(t_PCB *pcb_entrante)
{
    if (planificador == NULL || planificador->algoritmo_actual != CMN)
        return;

    pthread_t hilo;
    if (pthread_create(&hilo, NULL, hilo_desalojo_cmn, pcb_entrante) != 0)
    {
        log_error(logger, "No se pudo crear el hilo de chequeo de desalojo CMN para el proceso %d", pcb_entrante->PID);
        return;
    }
    pthread_detach(hilo);
}

t_PCB *monitor_enviar_a_cpu(int fd_conexion_cpu)
{
    t_PCB *pcb_a_enviar = tomar_proximo_listo();
    if (pcb_a_enviar == NULL)
    {
        log_info(logger, "No hay procesos en estado LISTO para ejecutar");
        return NULL;
    }

    enviar_proceso_a_ejecutar(fd_conexion_cpu, pcb_a_enviar);

    if (pcb_a_enviar->estado != EJECUTANDO)
    {
        log_error(logger, "Error: El proceso no pasó a estado EJECUTANDO después de enviarlo a la CPU");
        agregar_proceso_a_estado(LISTO, pcb_a_enviar);
    }

    return pcb_a_enviar;
}

//==========================================================================================
// CPU
//==========================================================================================

void *loop_escuchar_cpu(void *arg)
{
    t_cpu_context *cpu = arg;

    while (1)
    {
        t_paquete *p = recibir_paquete_socket(cpu->fd);

        if (!p)
        {
            eliminar_paquete(p);
            continue;
        }

        // Evitar condiciones de carrera al acceder al PCB de la CPU, bloqueando la CPU mientras se accede a su PCB para verificar el PID del proceso que respondió y cambiar su estado en consecuencia
        pthread_mutex_lock(&cpu->mutex);
        t_PCB *pcb = cpu->pcb;
        pthread_mutex_unlock(&cpu->mutex);

        if (pcb == NULL)
        {
            eliminar_paquete(p);
            continue;
        }

        if (!validar_tamano_y_pid(p, pcb))
        {
            eliminar_paquete(p);
            continue;
        }

        switch (p->codigo_operacion)
        {
        case CPU_RUNING:
            cambiar_estado(pcb, EJECUTANDO);
            break;

        case CPU_FINISH:
            cambiar_estado(pcb, TERMINADO);
            liberar_cpu(cpu);
            break;

        case CHECK_INTERRUPT:
            cambiar_estado(pcb, LISTO);
            liberar_cpu(cpu);
            break;

        case OP_SYSCALL:
        {
            t_solicitud_syscall *solicitud = deserializar_syscall(p->buffer);
            if (solicitud == NULL)
            {
                log_error(logger, "## (%d) Paquete OP_SYSCALL malformado", pcb->PID);
                liberar_cpu(cpu);
                break;
            }

            // atender_syscall decide si libera la CPU o redespacha el mismo
            // proceso a la misma CPU, según la syscall.
            atender_syscall(cpu, pcb, solicitud);
            destruir_solicitud_syscall(solicitud);
            break;
        }

        default:
            log_error(logger, "Opcode de CPU no soportado: %d", p->codigo_operacion);
            break;
        }

        eliminar_paquete(p);
    }
}

void iniciar_cpus()
{
    listado_cpus = list_create();
}

void agregar_cpu(int fd, char *id_cpu)
{
    t_cpu_context *cpu = malloc(sizeof(t_cpu_context));
    if (cpu == NULL)
    {
        log_error(logger, "No se pudo alocar contexto de CPU");
        close(fd);
        free(id_cpu);
        return;
    }

    cpu->fd = fd;
    cpu->id = id_cpu;
    cpu->fd_interrupciones = -1; // se asocia cuando llegue OP_IDENTIFICAR_CPU en atender_interrupciones
    cpu->libre = true;
    cpu->pcb = NULL;
    pthread_mutex_init(&cpu->mutex, NULL);

    list_add(listado_cpus, cpu);

    log_info(logger, "## CPU %s Conectada", cpu->id);

    pthread_t hilo_escucha;
    if (pthread_create(&hilo_escucha, NULL, loop_escuchar_cpu, cpu) != 0)
    {
        log_error(logger, "No se pudo crear el hilo de escucha para la CPU (fd=%d)", fd);
        return;
    }
    pthread_detach(hilo_escucha);
}

t_cpu_context *buscar_cpu_por_id(const char *id_cpu)
{
    if (listado_cpus == NULL)
        return NULL;

    for (int i = 0; i < list_size(listado_cpus); i++)
    {
        t_cpu_context *cpu = list_get(listado_cpus, i);
        if (cpu->id != NULL && strcmp(cpu->id, id_cpu) == 0)
            return cpu;
    }

    return NULL;
}

t_cpu_context *buscar_cpu_libre()
{
    if (listado_cpus == NULL)
        return NULL;

    for (int i = 0; i < list_size(listado_cpus); i++)
    {
        t_cpu_context *cpu = list_get(listado_cpus, i);

        pthread_mutex_lock(&cpu->mutex); // Bloquear la CPU para verificar si está libre

        if (cpu->libre)
        {
            cpu->libre = false; // reservar CPU

            pthread_mutex_unlock(&cpu->mutex);

            return cpu;
        }

        pthread_mutex_unlock(&cpu->mutex);
    }

    return NULL;
}

void liberar_cpu(t_cpu_context *cpu)
{
    pthread_mutex_lock(&cpu->mutex);

    cpu->libre = true;
    cpu->pcb = NULL;

    pthread_mutex_unlock(&cpu->mutex);
}

// Pausa/reanuda el despacho de loop_planificador durante la compactación de
// memoria (ver desalojar_todas_las_cpus).
static bool planificador_pausado = false;
static pthread_mutex_t mutex_planificador_pausado = PTHREAD_MUTEX_INITIALIZER;

void pausar_planificador(void)
{
    pthread_mutex_lock(&mutex_planificador_pausado);
    planificador_pausado = true;
    pthread_mutex_unlock(&mutex_planificador_pausado);
}

void reanudar_planificador(void)
{
    pthread_mutex_lock(&mutex_planificador_pausado);
    planificador_pausado = false;
    pthread_mutex_unlock(&mutex_planificador_pausado);
}

static bool planificador_esta_pausado(void)
{
    pthread_mutex_lock(&mutex_planificador_pausado);
    bool pausado = planificador_pausado;
    pthread_mutex_unlock(&mutex_planificador_pausado);
    return pausado;
}

void desalojar_todas_las_cpus(void)
{
    if (listado_cpus == NULL)
        return;

    t_list *cpus_desalojadas = list_create();

    for (int i = 0; i < list_size(listado_cpus); i++)
    {
        t_cpu_context *cpu = list_get(listado_cpus, i);

        pthread_mutex_lock(&cpu->mutex);
        t_PCB *pcb = cpu->pcb;
        bool ocupada = !cpu->libre && pcb != NULL;
        pthread_mutex_unlock(&cpu->mutex);

        if (!ocupada)
            continue;

        // Excepcional: al principio de LISTO, no al final (ver enunciado).
        cambiar_estado_al_frente(pcb, LISTO);
        log_info(logger, "## (%d) - Desalojado por compactación", pcb->PID);

        enviar_interupcion_a_proceso(cpu, pcb);
        list_add(cpus_desalojadas, cpu);
    }

    // Esperar (sondeando) a que cada CPU desalojada confirme el desalojo:
    // loop_escuchar_cpu marca cpu->libre = true cuando la CPU reporta
    // CHECK_INTERRUPT de forma asíncrona.
    for (int i = 0; i < list_size(cpus_desalojadas); i++)
    {
        t_cpu_context *cpu = list_get(cpus_desalojadas, i);

        bool libre = false;
        for (int intento = 0; intento < 200 && !libre; intento++)
        {
            pthread_mutex_lock(&cpu->mutex);
            libre = cpu->libre;
            pthread_mutex_unlock(&cpu->mutex);

            if (!libre)
                usleep(50000); // 50ms, hasta ~10s en total
        }

        if (!libre)
            log_error(logger, "Timeout esperando que la CPU (fd=%d) confirme el desalojo por compactación", cpu->fd);
    }

    list_destroy(cpus_desalojadas);
}

void *loop_planificador(void *arg)
{
    while (1)
    {
        if (planificador_esta_pausado())
            continue;

        t_cpu_context *cpu = buscar_cpu_libre();

        if (cpu == NULL)
            continue;

        t_PCB *pcb = tomar_proximo_listo();

        if (pcb == NULL)
        {
            liberar_cpu(cpu);
            continue;
        }

        pthread_mutex_lock(&cpu->mutex);

        cpu->pcb = pcb;
        cpu->libre = false;

        pthread_mutex_unlock(&cpu->mutex);

        enviar_proceso_a_ejecutar(
            cpu->fd,
            pcb);

        if (planificador->algoritmo_actual == RR)
        {
            // Creo un hilo que espera el quantum para enviar una interrupción al proceso si este no terminó de ejecutarse
            t_interruption *interruption = malloc(sizeof(t_interruption));

            interruption->quantum = planificador->configuracion_algoritmo.rr.quantum;
            interruption->cpu = cpu;
            interruption->proceso_ejecutando = pcb;

            pthread_t hilo_espera_quantum;
            pthread_create(&hilo_espera_quantum, NULL, esperar_quantum, interruption);
            pthread_detach(hilo_espera_quantum);
        }
    }
}

//==========================================================================================
// FIFO
//==========================================================================================

t_planificador inicializar_fifo(t_config *config)
{
    t_planificador planificador;

    planificador.algoritmo_actual = FIFO;

    memset(&planificador.configuracion_algoritmo.fifo, 0, sizeof(config_cola_FIFO));

    return planificador;
}

void ejecutar_fifo(int fd_conexion_cpu)
{
   monitor_enviar_a_cpu(fd_conexion_cpu);
}

//==========================================================================================
// RR
//==========================================================================================

t_planificador inicializar_rr(t_config *config)
{
    int quantum = config_get_int_value(config, "RR_QUANTUM");

    t_planificador planificador;
    planificador.algoritmo_actual = RR;
    planificador.configuracion_algoritmo.rr.quantum = quantum;

    return planificador;
}

void *esperar_quantum(void *arg)
{
    t_interruption *interruption_config = arg;

    usleep(interruption_config->quantum * 1000); // Convertir quantum de milisegundos a microsegundos

    if (interruption_config->proceso_ejecutando && interruption_config->proceso_ejecutando->estado == EJECUTANDO)
    {
        enviar_interupcion_a_proceso(
            interruption_config->cpu,
            interruption_config->proceso_ejecutando);
    }

    free(interruption_config);
    return NULL;
}

void ejecutar_rr(t_cpu_context *cpu)
{
    // Tomo el proceso del estado LISTO y lo envío a la CPU para que se ejecute
    t_PCB *pcb_enviado = monitor_enviar_a_cpu(cpu->fd);

    // Si el proceso fue enviado a la cpu ejecuto un hilo que espera el quantum para enviar una interrupción al proceso si este no terminó de ejecutarse
    if(pcb_enviado != NULL) {
        // Creo un hilo que espera el quantum para enviar una interrupción al proceso si este no terminó de ejecutarse
        t_interruption *interruption = malloc(sizeof(t_interruption));

        interruption->quantum = planificador->configuracion_algoritmo.rr.quantum;
        interruption->cpu = cpu;
        interruption->proceso_ejecutando = pcb_enviado;

        pthread_t hilo_espera_quantum;
        pthread_create(&hilo_espera_quantum, NULL, esperar_quantum, interruption);
        pthread_detach(hilo_espera_quantum);
    }

}

//==========================================================================================
// CMN
//==========================================================================================

t_algoritmo_planificacion convertir_string_a_algoritmo(char* string)
{
    if (strcmp(string, "FIFO") == 0)
        return FIFO;
    else if (strcmp(string, "RR") == 0)
        return RR;
    else if (strcmp(string, "CMN") == 0)
        return CMN;
    else
    {
        log_error(logger, "Algoritmo de planificación no reconocido: %s", string);
        abort();
    }
}

t_planificador inicializar_cmn(t_config *config)
{
    t_planificador planificador;
    planificador.algoritmo_actual = CMN;
    config_tabla_CMN* cmn = &planificador.configuracion_algoritmo.cmn;

    char** queues_algorithms = config_get_array_value(
        config,
        "QUEUES_ALGORITHMS"
    );

    char** quantums = config_get_array_value(
        config,
        "QUANTUM_PER_LEVEL"
    );

    int cantidad = 0;
    while(queues_algorithms[cantidad] != NULL)
    {
        cantidad++;
    }

    cmn->desalojo_habilitado = strcmp(
        config_get_string_value( config, "QUEUE_PREEMPTION"),
        "TRUE"
    ) == 0;
    cmn->cantidad_niveles_prioridad = cantidad;
    cmn->algoritmos_por_nivel = malloc(sizeof(t_algoritmo_planificacion)* cantidad);
    cmn->quantums_por_nivel = malloc(sizeof(int) * cantidad);

    for(int i = 0; i < cantidad; i++)
    {
        cmn->algoritmos_por_nivel[i] =
            convertir_string_a_algoritmo(
                queues_algorithms[i]
            );

        cmn->quantums_por_nivel[i] =
            string_a_entero(
                quantums[i]
            );
    }

    return planificador;
}

bool comparar_prioridad(void* a, void* b)
{
    t_PCB* pcb_a = (t_PCB*) a;
    t_PCB* pcb_b = (t_PCB*) b;

    return pcb_a->prioridad_heredada <= pcb_b->prioridad_heredada;
}

void ejecutar_cmn(t_cpu_context *cpu)
{
    t_PCB *pcb_enviado = monitor_enviar_a_cpu(cpu->fd);

    if(pcb_enviado != NULL && planificador
        ->configuracion_algoritmo.cmn.algoritmos_por_nivel[ pcb_enviado->prioridad_heredada ] == RR
    ){
        t_interruption *interruption = malloc(sizeof(t_interruption));

        interruption->quantum = planificador->configuracion_algoritmo.cmn.quantums_por_nivel[ pcb_enviado->prioridad_heredada ];
        interruption->cpu = cpu;
        interruption->proceso_ejecutando = pcb_enviado;

        pthread_t hilo_espera_quantum;
        pthread_create(&hilo_espera_quantum, NULL, esperar_quantum, interruption);
        pthread_detach(hilo_espera_quantum);
    }
}