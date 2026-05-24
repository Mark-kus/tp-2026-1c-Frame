#include "corto_plazo.h"

t_algoritmo_planificacion planificador_de_string_a_enum(const char *codigo)
{
    if (strcmp(codigo, "FIFO") == 0)
        return FIFO;
    else if (strcmp(codigo, "RR") == 0)
        return RR;
    else if (strcmp(codigo, "CMN") == 0)
        return CMN;
    else
        return -1; // Código no reconocido
}

char* planificador_de_enum_a_string(t_algoritmo_planificacion codigo)
{
    switch (codigo)
    {
    case FIFO:
        return "FIFO";
    case RR:
        return "RR";
    case CMN:
        return "CMN";
    default:
        return "DESCONOCIDO";
    }
}

static int cantidad_elementos(char **array)
{
    if(array == NULL)
        return 0;

    int cantidad = 0;

    while(array[cantidad] != NULL)
        cantidad++;

    return cantidad;
}

t_planificador inicializar_fifo(t_config *config)
{
    t_planificador planificador;

    planificador.algoritmo_actual = FIFO;

    memset(&planificador.configuracion_algoritmo.fifo, 0, sizeof(config_cola_FIFO));

    return planificador;
}

t_planificador inicializar_rr(t_config *config)
{
    int quantum = config_get_int_value(config, "RR_QUANTUM");
    
    t_planificador planificador;
    planificador.algoritmo_actual = RR;
    planificador.configuracion_algoritmo.rr.quantum = quantum;

    return planificador;
}

t_planificador inicializar_cmn(t_config *config)
{
    t_planificador planificador;

    char **queues_algorithms = config_get_array_value(config,"QUEUES_ALGORITHMS");
    char **quantum_per_level = config_get_array_value(config, "QUANTUM_PER_LEVEL");
    bool queue_preemption = string_equals_ignore_case(
        config_get_string_value(config, "QUEUE_PREEMPTION"), "TRUE"
    );

    int cantidad_colas = cantidad_elementos(queues_algorithms);

    planificador.algoritmo_actual = CMN;

    //Vieja implementacion pero hay que adaptarla a lo que tenemos ahora, por eso la dejo comentada
    // t_list* lista_listos = obtener_lista_por_estado(LISTO);

    // config_tabla_CMN *tabla = &planificador.configuracion_algoritmo.cmn;
    // tabla->cantidad_niveles_prioridad = cantidad_colas;
    // tabla->desalojo_habilitado = queue_preemption;
    // tabla->colas = malloc(sizeof(config_cola_CMN)* cantidad_colas);

    // for (int i = 0; i < cantidad_colas; i++)
    // {
    //     config_cola_CMN *cola = &tabla->colas[i];

    //     cola->nivel_de_prioridad = i;
    //     cola->algoritmo_de_la_cola = planificador_de_string_a_enum(queues_algorithms[i]);
    //     if (cola->algoritmo_de_la_cola== RR)
    //     {
    //         cola->config.rr.quantum = atoi(quantum_per_level[i]);
    //     }

    //     cola->cola_cmn = list_create();
    // }

    return planificador;
}

t_planificador inicializar_planificador(t_config *config)
{
    char *algoritmo_str =config_get_string_value(config, "PLANIFICATION_ALGORITHM");

    t_algoritmo_planificacion algoritmo = planificador_de_string_a_enum(algoritmo_str);

    switch (algoritmo)
    {
        case FIFO:
            return inicializar_fifo(config);

        case RR:
            return inicializar_rr(config);

        case CMN:
            return inicializar_cmn(config);

        default:
            log_error(logger,"Algoritmo desconocido");
            abort();
    }
}

/*
* Envia un proceso a ejecutar a la CPU y espera la respuesta de que el proceso se está ejecutando
* fd_conexion_cpu: descriptor del socket de conexión con la CPU
* pcb: dirección de memoria del PCB del proceso a ejecutar
*/
void enviar_proceso_a_ejecutar(int fd_conexion_cpu, t_PCB *pcb)
{
    t_paquete* proceso_a_ejecutar = crear_paquete(EXECUTE_PROCESS);

    if (proceso_a_ejecutar == NULL)
        return;

    proceso_a_ejecutar->buffer->size = sizeof(uint32_t);
    proceso_a_ejecutar->buffer->stream = malloc(sizeof(uint32_t));

    if (proceso_a_ejecutar->buffer->stream == NULL){
        eliminar_paquete(proceso_a_ejecutar);
        return;
    }

    memcpy(proceso_a_ejecutar->buffer->stream, &pcb->PID ,sizeof(uint32_t));

    if (enviar_paquete(fd_conexion_cpu, proceso_a_ejecutar) == -1){
        log_error(logger,"Error enviando PID");
    }

    eliminar_paquete(proceso_a_ejecutar);

    t_paquete* paquete_respuesta = recibir_paquete_socket(fd_conexion_cpu); 

    if(paquete_respuesta == NULL){
        log_error(logger,"Error recibiendo respuesta de ejecución");
        return;
    }

    if(paquete_respuesta->codigo_operacion != CPU_RUNING ){
        log_error(logger,"Error en la ejecución del proceso en CPU");
        eliminar_paquete(paquete_respuesta);   
        return;
    }

    uint32_t pid_respuesta;
    memcpy(&pid_respuesta, paquete_respuesta->buffer->stream, sizeof(uint32_t));

    if(pid_respuesta != pcb->PID){
        log_error(logger,"Error: PID de respuesta no coincide con el PID del proceso a ejecutar");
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
        //TODO: IMPLEMENTAR DESALOJO PARA CMN
        break;
    
    case FIFO:
    case RR:
        cambiar_estado(pcb, LISTO);
        break;

    default:
        log_error(logger, "Algoritmo desconocido en función desalojar_proceso");
        break;
    }

}

void ejecutar_fifo(int fd_conexion_cpu)
{
    // Implementación del algoritmo FIFO
    t_list* lista_listos = obtener_lista_por_estado(LISTO);
    if(lista_listos == NULL || list_is_empty(lista_listos))
    {        
        log_info(logger, "No hay procesos en estado LISTO para ejecutar");
        return;
    }
    t_PCB* pcb_a_enviar = list_remove(lista_listos, 0);
    if (pcb_a_enviar != NULL)
    {
        enviar_proceso_a_ejecutar(fd_conexion_cpu, pcb_a_enviar);
    }
}

void enviar_interupcion_a_proceso(int fd_conexion_cpu, t_PCB *pcb)
{
    t_paquete* paquete = crear_paquete(CHECK_INTERRUPT);

    if (paquete == NULL)
        return;

    paquete->buffer->size = sizeof(uint32_t);
    paquete->buffer->stream = malloc(sizeof(uint32_t));

    if (paquete->buffer->stream == NULL){
        eliminar_paquete(paquete);
        return;
    }

    int32_t pid_solicitud = pcb->PID;
    memcpy(paquete->buffer->stream, &pid_solicitud , sizeof(uint32_t));

    if (enviar_paquete(fd_conexion_cpu, paquete) == -1){
        log_error(logger,"Error enviando PID");
        eliminar_paquete(paquete);
        return;
    }
    
    eliminar_paquete(paquete);

    // Esperar respuesta de interrupción del proceso del CPU
    t_paquete* paquete_respuesta = recibir_paquete_socket(fd_conexion_cpu);
    
    if(paquete_respuesta == NULL || paquete_respuesta->codigo_operacion != CHECK_INTERRUPT){
        log_error(logger,"Error recibiendo respuesta de interrupcion");
        eliminar_paquete(paquete_respuesta);   
        return ;
    }

    if(paquete_respuesta->buffer->size != sizeof(uint32_t)){
        log_error(logger, "Tamaño de respuesta inválido");

        eliminar_paquete(paquete_respuesta);

        return ;
    }
    uint32_t pid_respuesta = *(uint32_t*)paquete_respuesta->buffer->stream;

    if(pid_respuesta != pid_solicitud){
        log_error(logger,"Error: PID de respuesta no coincide con el PID del proceso a desalojar");
        eliminar_paquete(paquete_respuesta);   
        return ;
    }

    cambiar_estado(pcb, LISTO);
    eliminar_paquete(paquete_respuesta);   
}   

void* esperar_quantum(void* arg)
{
    t_interruption* interruption_config = arg;

    usleep(interruption_config->quantum * 1000); // Convertir quantum de milisegundos a microsegundos

    if (interruption_config->proceso_ejecutando && interruption_config->proceso_ejecutando->estado == EJECUTANDO)
    {
        enviar_interupcion_a_proceso(
            interruption_config->fd_conexion_cpu, 
            interruption_config->proceso_ejecutando
        );
    }

    free(interruption_config);
    return NULL;
}

void ejecutar_rr(int fd_conexion_cpu)
{
    // Implementación del algoritmo Round Robin
    t_list* lista_listos = obtener_lista_por_estado(LISTO);
    if(lista_listos == NULL || list_is_empty(lista_listos))
    {        
        log_info(logger, "No hay procesos en estado LISTO para ejecutar");
        return;
    }

    t_PCB *pcb_a_enviar = list_remove(lista_listos, 0);
     if (pcb_a_enviar != NULL){
        enviar_proceso_a_ejecutar(fd_conexion_cpu, pcb_a_enviar);
    }

    //Creo un hilo que espera el quantum para enviar una interrupción al proceso si este no terminó de ejecutarse
    t_interruption* interruption = malloc(sizeof(t_interruption));

    interruption->quantum = planificador->configuracion_algoritmo.rr.quantum;
    interruption->fd_conexion_cpu = fd_conexion_cpu;
    interruption->proceso_ejecutando = pcb_a_enviar;

    pthread_t hilo_espera_quantum;
    pthread_create(&hilo_espera_quantum, NULL, esperar_quantum, interruption);
    pthread_detach(hilo_espera_quantum);
}

void ejecutar_cmn(int fd_conexion_cpu)
{
    // Implementación del algoritmo CMN
}

// FUNCION LISTENER DE MAIN PARA RESPUESTAS DE CPU --> la idea es que esta función se ejecute en un hilo aparte
// cada vez que se envíe un proceso a ejecutar a la CPU, y que espere la respuesta de que el proceso se está 
// ejecutando o que terminó de ejecutarse, para así poder cambiar el estado del proceso en consecuencia
void loop_esperar_respuesta_cpu(int fd_conexion_cpu, t_PCB *pcb)
{
    while(1){
            t_paquete* paquete_respuesta = recibir_paquete_socket(fd_conexion_cpu);
            
            if(paquete_respuesta == NULL){
                log_error(logger,"Error recibiendo respuesta de la CPU de socket: %i", fd_conexion_cpu);
                eliminar_paquete(paquete_respuesta);   
                return ;
            }

            if(paquete_respuesta->buffer->size != sizeof(uint32_t)){
                log_error(logger, "Tamaño de respuesta inválido");
                eliminar_paquete(paquete_respuesta);
                return ;
            }

            uint32_t pid_respuesta = *(uint32_t*)paquete_respuesta->buffer->stream;

            if(pid_respuesta != pcb->PID)
            {
                log_error(logger,"Error: PID de respuesta no coincide con el PID del proceso a ejecutar");
                eliminar_paquete(paquete_respuesta);   
                return ;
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


// FUNCIONES PARA IMPLENTACION CON MULTIPLES CPUS
// Función para buscar una CPU libre en el listado de CPUs, y marcarla como ocupada para reservarla
t_cpu_context* buscar_cpu_libre()
{
    if(listado_cpus == NULL) return NULL;

    for (int i = 0; i < list_size(listado_cpus); i++)
    {
        t_cpu_context* cpu = list_get(listado_cpus, i);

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

// Función para liberar una CPU después de que un proceso terminó de ejecutarse o fue desalojado
void liberar_cpu(t_cpu_context* cpu)
{
    pthread_mutex_lock(&cpu->mutex);

    cpu->libre = true;
    cpu->pcb = NULL;

    pthread_mutex_unlock(&cpu->mutex);
}

// Función para escuchar respuestas de la CPU en un hilo aparte, para poder cambiar el estado del proceso en consecuencia
void* loop_escuchar_cpu(void* arg)
{
    t_cpu_context* cpu=arg;

    while(1)
    {
        t_paquete* p = recibir_paquete_socket(cpu->fd);

        if(!p){
            eliminar_paquete(p);
            continue;
        }

        if(p->buffer->size != sizeof(uint32_t)){
            eliminar_paquete(p);
            continue;
        }

        // Evitar condiciones de carrera al acceder al PCB de la CPU, bloqueando la CPU mientras se accede a su PCB para verificar el PID del proceso que respondió y cambiar su estado en consecuencia
        pthread_mutex_lock(&cpu->mutex);
        t_PCB* pcb = cpu->pcb;
        pthread_mutex_unlock(&cpu->mutex);

        if(pcb == NULL){
            eliminar_paquete(p);
            continue;
        }
        
        uint32_t pid_respuesta = *(uint32_t*)p->buffer->stream;
        if(pid_respuesta != pcb->PID){
            log_error(logger,"Error: PID de respuesta no coincide con el PID del proceso a ejecutar");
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
            }

        eliminar_paquete(p);
    }
}

void* loop_planificador(void* arg)
{
    while(1)
    {
        t_cpu_context* cpu = buscar_cpu_libre();

        if(cpu==NULL)
            continue;

        t_list* lista_listos = obtener_lista_por_estado(LISTO);
        if(lista_listos == NULL || list_is_empty(lista_listos)){
            liberar_cpu(cpu);
            continue;
        }
        t_PCB* pcb = list_remove(lista_listos, 0);

        if(pcb==NULL)
            continue;
            
        pthread_mutex_lock(&cpu->mutex);
        
        cpu->pcb=pcb;
        cpu->libre=false;

        pthread_mutex_unlock(&cpu->mutex);

        enviar_proceso_a_ejecutar(
            cpu->fd,
            pcb
        );

        if(planificador->algoritmo_actual==RR)
        {
            //Creo un hilo que espera el quantum para enviar una interrupción al proceso si este no terminó de ejecutarse
            t_interruption* interruption = malloc(sizeof(t_interruption));

            interruption->quantum = planificador->configuracion_algoritmo.rr.quantum;
            interruption->fd_conexion_cpu = cpu->fd;
            interruption->proceso_ejecutando = pcb;

            pthread_t hilo_espera_quantum;
            pthread_create(&hilo_espera_quantum, NULL, esperar_quantum, interruption);
            pthread_detach(hilo_espera_quantum);
        }
    }
}

//TODO: implementar función para levantar hilos de escucha de CPU y planificador, y para agregar CPUs al listado de CPUs
void iniciar_cpus()
{
    listado_cpus = list_create();
}