#include "corto_plazo.h"

static pthread_mutex_t mutex_listos = PTHREAD_MUTEX_INITIALIZER;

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

void enviar_proceso_a_ejecutar(int fd_conexion_cpu, t_PCB *pcb)
{
    t_paquete *proceso_a_ejecutar = crear_paquete(EXECUTE_PROCESS);

    if (proceso_a_ejecutar == NULL) {
        eliminar_paquete(proceso_a_ejecutar);
        return;
    }

    uint32_t size = sizeof(uint32_t);
    void *stream = malloc(size);
    if (stream == NULL)
    {
        eliminar_paquete(proceso_a_ejecutar);
        return;
    }
    memcpy(stream, &pcb->PID, sizeof(uint32_t));

    if (enviar_y_eliminar_paquete(fd_conexion_cpu, EXECUTE_PROCESS, stream, size) == -1)
    {
        log_error(logger, "Error enviando PID");
    }

    t_paquete *paquete_respuesta = recibir_paquete_socket(fd_conexion_cpu);

    if (paquete_respuesta == NULL)
    {
        log_error(logger, "Error recibiendo respuesta de ejecución");
        return;
    }

    if (paquete_respuesta->codigo_operacion != CPU_RUNING)
    {
        log_error(logger, "Error en la ejecución del proceso en CPU");
        eliminar_paquete(paquete_respuesta);
        return;
    }

    uint32_t pid_respuesta;
    memcpy(&pid_respuesta, paquete_respuesta->buffer->stream, sizeof(uint32_t));

    if (pid_respuesta != pcb->PID)
    {
        log_error(logger, "Error: PID de respuesta no coincide con el PID del proceso a ejecutar");
    }

    eliminar_paquete(paquete_respuesta);
    cambiar_estado(pcb, EJECUTANDO);
}

void desalojar_proceso(t_PCB *pcb)
{
    // Implementación del desalojo de un proceso, que puede ser por fin de quantum o por prioridad
    switch (planificador->algoritmo_actual)
    {
    case CMN:
        // TODO: IMPLEMENTAR DESALOJO PARA CMN
        break;

    case FIFO:
    case RR:
        cambiar_estado(pcb, LISTO);
        break;

    default:
        log_error(logger, "Algoritmo inválido en función desalojar_proceso");
        break;
    }
}

void enviar_interupcion_a_proceso(int fd_conexion_cpu, t_PCB *pcb)
{
    t_paquete *paquete = crear_paquete(CHECK_INTERRUPT);

    if (paquete == NULL)
        return;

    uint32_t size = sizeof(uint32_t);
    void *stream = malloc(size);
    if (stream == NULL)
    {
        eliminar_paquete(paquete);
        return;
    }
    int32_t pid_solicitud = pcb->PID;
    memcpy(stream, &pid_solicitud, sizeof(uint32_t));

    if (enviar_y_eliminar_paquete(fd_conexion_cpu, CHECK_INTERRUPT, stream, size) == -1)
    {
        log_error(logger, "Error enviando PID");
        eliminar_paquete(paquete);
        return;
    }

    // Esperar respuesta de interrupción del proceso del CPU
    t_paquete *paquete_respuesta = recibir_paquete_socket(fd_conexion_cpu);

    if (paquete_respuesta == NULL || paquete_respuesta->codigo_operacion != CHECK_INTERRUPT)
    {
        log_error(logger, "Error recibiendo respuesta de interrupcion");
        eliminar_paquete(paquete_respuesta);
        return;
    }

    if (paquete_respuesta->buffer->size != sizeof(uint32_t))
    {
        log_error(logger, "Tamaño de respuesta inválido");

        eliminar_paquete(paquete_respuesta);

        return;
    }
    uint32_t pid_respuesta = *(uint32_t *)paquete_respuesta->buffer->stream;

    if (pid_respuesta != pid_solicitud)
    {
        log_error(logger, "Error: PID de respuesta no coincide con el PID del proceso a desalojar");
        eliminar_paquete(paquete_respuesta);
        return;
    }

    cambiar_estado(pcb, LISTO);
    eliminar_paquete(paquete_respuesta);
}

void desalojar_proceso_cmn(t_PCB *pcb){
    t_list *lista_listos = obtener_lista_por_estado(EJECUTANDO);

    bool _has_a(void* ptr) {
        t_PCB* process = (t_PCB*) ptr;
        return pcb->PID == process->PID;
    }
    
    t_PCB* removed = list_remove_by_condition(lista_listos, _has_a);

    if(removed)
    {
        agregar_pcb_a_cola_prioritaria(removed);
        cambiar_estado(pcb, LISTO);
    }

}

t_PCB * monitor_enviar_a_cpu(int fd_conexion_cpu)
{
    t_list *lista_listos = obtener_lista_por_estado(LISTO);
    if (lista_listos == NULL || list_is_empty(lista_listos))
    {
        log_info(logger, "No hay procesos en estado LISTO para ejecutar");
        return NULL;
    }

    pthread_mutex_lock(&mutex_listos);
    t_PCB *pcb_a_enviar = list_remove(lista_listos, 0);
    
    if (pcb_a_enviar != NULL)
    {
        log_info(
            logger, 
            "## %d Toma el Mutex mutex_listos", 
            pcb_a_enviar->PID
        );

        enviar_proceso_a_ejecutar(
            fd_conexion_cpu,
            pcb_a_enviar
        );

        if(pcb_a_enviar->estado != EJECUTANDO) {
            log_error(logger, "Error: El proceso no pasó a estado EJECUTANDO después de enviarlo a la CPU");
            if(planificador->algoritmo_actual == CMN){
                agregar_pcb_a_cola_prioritaria(pcb_a_enviar); 
            } else {
                list_add_in_index(lista_listos, 0, pcb_a_enviar); // la mando al principio de vuelta
            }
        }
    }
    pthread_mutex_unlock(&mutex_listos);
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

        if (p->buffer->size != sizeof(uint32_t))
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

        uint32_t pid_respuesta = *(uint32_t *)p->buffer->stream;
        if (pid_respuesta != pcb->PID)
        {
            log_error(logger, "Error: PID de respuesta no coincide con el PID del proceso a ejecutar");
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

        default:
            log_error(logger, "Opcode de CPU no soportado: %d", p->codigo_operacion);
            break;
        }

        eliminar_paquete(p);
    }
}

// TODO: implementar función para levantar hilos de escucha de CPU y planificador, y para agregar CPUs al listado de CPUs
void iniciar_cpus()
{
    listado_cpus = list_create();
}

void loop_esperar_respuesta_cpu(int fd_conexion_cpu, t_PCB *pcb)
{
    while (1)
    {
        t_paquete *paquete_respuesta = recibir_paquete_socket(fd_conexion_cpu);

        if (paquete_respuesta == NULL)
        {
            log_error(logger, "Error recibiendo respuesta de la CPU de socket: %i", fd_conexion_cpu);
            eliminar_paquete(paquete_respuesta);
            return;
        }

        if (paquete_respuesta->buffer->size != sizeof(uint32_t))
        {
            log_error(logger, "Tamaño de respuesta inválido");
            eliminar_paquete(paquete_respuesta);
            return;
        }

        uint32_t pid_respuesta = *(uint32_t *)paquete_respuesta->buffer->stream;

        if (pid_respuesta != pcb->PID)
        {
            log_error(logger, "Error: PID de respuesta no coincide con el PID del proceso a ejecutar");
            eliminar_paquete(paquete_respuesta);
            return;
        }

        switch (paquete_respuesta->codigo_operacion)
        {
        case CPU_RUNING:
            cambiar_estado(pcb, EJECUTANDO);
            break;

        case CPU_FINISH:
            cambiar_estado(pcb, TERMINADO);
            break;

        case CHECK_INTERRUPT:
            cambiar_estado(pcb, LISTO);
            break;

        default:
            break;
        }

        eliminar_paquete(paquete_respuesta);
    }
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

void *loop_planificador(void *arg)
{
    while (1)
    {
        t_cpu_context *cpu = buscar_cpu_libre();

        if (cpu == NULL)
            continue;

        t_list *lista_listos = obtener_lista_por_estado(LISTO);
        if (lista_listos == NULL || list_is_empty(lista_listos))
        {
            liberar_cpu(cpu);
            continue;
        }
        t_PCB *pcb = list_remove(lista_listos, 0);

        if (pcb == NULL)
            continue;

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
            interruption->fd_conexion_cpu = cpu->fd;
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
            interruption_config->fd_conexion_cpu,
            interruption_config->proceso_ejecutando);
    }

    free(interruption_config);
    return NULL;
}

void ejecutar_rr(int fd_conexion_cpu)
{
    // Tomo el proceso del estado LISTO y lo envío a la CPU para que se ejecute
    t_PCB *pcb_enviado = monitor_enviar_a_cpu(fd_conexion_cpu);

    // Si el proceso fue enviado a la cpu ejecuto un hilo que espera el quantum para enviar una interrupción al proceso si este no terminó de ejecutarse
    if(pcb_enviado != NULL) {
        // Creo un hilo que espera el quantum para enviar una interrupción al proceso si este no terminó de ejecutarse
        t_interruption *interruption = malloc(sizeof(t_interruption));

        interruption->quantum = planificador->configuracion_algoritmo.rr.quantum;
        interruption->fd_conexion_cpu = fd_conexion_cpu;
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

bool proceso_de_menor_prioridad_ejecutando(t_PCB* pcb)
{
    t_list *lista_ejecutando = obtener_lista_por_estado(EJECUTANDO);

    for (int i = 0; i < list_size(lista_ejecutando); i++)
    {
        t_PCB* proceso = list_get(lista_ejecutando, i);

        if (proceso->prioridad_heredada > pcb->prioridad_heredada)
        {
            return true;
        }
    }

    return false;
}

void agregar_pcb_a_cola_prioritaria(t_PCB* pcb)
{
    t_list *lista_listos = obtener_lista_por_estado(LISTO);
    pthread_mutex_lock(&mutex_listos);
        list_add_sorted(lista_listos, pcb, comparar_prioridad); 
    pthread_mutex_unlock(&mutex_listos);
    cambiar_estado(pcb, LISTO);

    // Si validar si el desalojo esta activado y desalojar si hay un proceso menos prioritario ejecutando
    if(planificador->configuracion_algoritmo.cmn.desalojo_habilitado && proceso_de_menor_prioridad_ejecutando(pcb)) {
        desalojar_proceso(pcb);
    }
}

void ejecutar_cmn(int fd_conexion_cpu)
{
    t_PCB *pcb_enviado = monitor_enviar_a_cpu(fd_conexion_cpu);

    if(pcb_enviado != NULL && planificador
        ->configuracion_algoritmo.cmn.algoritmos_por_nivel[ pcb_enviado->prioridad_heredada ] == RR
    ){
        t_interruption *interruption = malloc(sizeof(t_interruption));

        interruption->quantum = planificador->configuracion_algoritmo.cmn.quantums_por_nivel[ pcb_enviado->prioridad_heredada ];
        interruption->fd_conexion_cpu = fd_conexion_cpu;
        interruption->proceso_ejecutando = pcb_enviado;

        pthread_t hilo_espera_quantum;
        pthread_create(&hilo_espera_quantum, NULL, esperar_quantum, interruption);
        pthread_detach(hilo_espera_quantum);
    }
}