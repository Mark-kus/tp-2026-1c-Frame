#include "corto_plazo.h"
#include "syscalls.h"
#include "largo_plazo.h"
#include "pausa.h"
#include <unistd.h>

//==========================================================================================
// FUNCIONES DE PLANIFICACION
//==========================================================================================

t_planificador inicializar_planificador(t_config *config)
{
    char *algoritmo_str = config_get_string_value(config, "PLANIFICATION_ALGORITHM");

    if (algoritmo_str == NULL)
    {
        log_error(logger, "Algoritmo de planificación no reconocido: %s", algoritmo_str);
        abort();
    }
    else if (strcmp(algoritmo_str, "FIFO") == 0)
    {
        return inicializar_fifo(config);
    }
    else if (strcmp(algoritmo_str, "RR") == 0)
    {
        return inicializar_rr(config);
    }
    else if (strcmp(algoritmo_str, "CMN") == 0)
    {
        return inicializar_cmn(config);
    }
    else
    {
        log_error(logger, "Algoritmo de planificación no reconocido: %s", algoritmo_str);
        abort();
    }
}

// Protege la estructura de listado_cpus y la seccion critica de despacho/desalojo.
// Antes listado_cpus se modificaba desde el hilo de accept y se recorria desde el
// hilo planificador sin ningun lock.
static pthread_mutex_t mutex_listado_cpus = PTHREAD_MUTEX_INITIALIZER;

// Motivos que manda la CPU en el segundo uint32 de CPU_FINISH / CHECK_INTERRUPT.
// Tienen que coincidir con t_motivo_retorno de cpu/src/interrupt.h.
#define MOTIVO_CPU_SIN_INTERRUPCION 0
#define MOTIVO_CPU_QUANTUM 1
#define MOTIVO_CPU_SYSCALL 2
#define MOTIVO_CPU_ERROR 3
#define MOTIVO_CPU_SEG_FAULT 4

// Traduce el motivo que vino en el paquete al texto del log obligatorio de
// finalizacion. Si el paquete no trae motivo (CPU vieja), asume fin normal.
static const char *motivo_retorno_a_string(t_paquete *paquete)
{
    if (paquete->buffer->size < sizeof(uint32_t) * 2)
        return "EXIT";

    uint32_t motivo;
    memcpy(&motivo, (char *)paquete->buffer->stream + sizeof(uint32_t), sizeof(uint32_t));

    switch (motivo)
    {
    case MOTIVO_CPU_SEG_FAULT:
        return "SEG_FAULT";
    case MOTIVO_CPU_ERROR:
        return "ERROR_CPU";
    default:
        return "EXIT";
    }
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

void enviar_proceso_a_ejecutar(int fd_dispatch, t_PCB *pcb)
{
    uint32_t size = sizeof(uint32_t);
    void *stream = malloc(size);
    if (stream == NULL)
        return;

    memcpy(stream, &pcb->PID, sizeof(uint32_t));

    if (enviar_y_eliminar_paquete(fd_dispatch, EXECUTE_PROCESS, stream, size) == -1)
        log_error(logger, "Error enviando EXECUTE_PROCESS del proceso %d", pcb->PID);
}

void enviar_interupcion_a_proceso(int fd_interrupt, uint32_t pid, t_motivo_interrupcion motivo)
{
    if (fd_interrupt < 0)
    {
        log_error(logger, "## (%d) No se puede interrumpir: la CPU no tiene canal de interrupciones", pid);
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
        // Va el PID para que la CPU pueda descartar una interrupción que llegó tarde y
        // ya no corresponde al proceso que tiene cargado.
        uint32_t size = sizeof(uint32_t) * 2;
        void *stream = malloc(size);
        if (stream == NULL)
            return;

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
        uint32_t motivo_serializado = (uint32_t)motivo;
        memcpy(stream, &pid, sizeof(uint32_t));
        memcpy((char *)stream + sizeof(uint32_t), &motivo_serializado, sizeof(uint32_t));

        if (enviar_y_eliminar_paquete(fd_interrupt, OP_INTERRUPCION, stream, size) == -1)
            log_error(logger, "## (%d) Error enviando la interrupción a la CPU", pid);
    }

    t_PCB *proceso_de_menor_prioridad(t_PCB * pcb_entrante)
    {
        // Se devuelve un snapshot: el caller va a necesitar mutex_listado_cpus para
        // interrumpir, y tomarlo con mutex_listado_procesos en la mano invierte el
        // orden de locks. Antes esta lista se recorría sin ningún lock.
        t_PCB *peor_priorizado = NULL;

        bloquear_listado_procesos();

        t_list *lista_ejecutando = obtener_lista_por_estado(EJECUTANDO);
        for (int i = 0; i < list_size(lista_ejecutando); i++)
        {
            t_PCB *proceso = list_get(lista_ejecutando, i);

            bool es_peor_que_el_entrante = proceso->prioridad_heredada > pcb_entrante->prioridad_heredada;
            bool es_el_peor_hasta_ahora = peor_priorizado == NULL || proceso->prioridad_heredada > peor_priorizado->prioridad_heredada;

            if (es_peor_que_el_entrante && es_el_peor_hasta_ahora)
                peor_priorizado = proceso;
        }

        desbloquear_listado_procesos();

        return peor_priorizado;
    }

    void desalojar_proceso(t_PCB * pcb_entrante)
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

        // El cambio a LISTO lo hace loop_escuchar_cpu cuando la CPU devuelve el proceso.
        // Marcarlo READY acá dejaría al proceso planificable mientras la CPU física
        // todavía lo está ejecutando.
        interrumpir_proceso_en_cpu(victima, INT_PRIORIDAD);
    }

    void interrumpir_proceso_en_cpu(t_PCB * victima, t_motivo_interrupcion motivo)
    {
        if (listado_cpus == NULL)
            return;

        if (victima == NULL)
            return;

        int fd_interrupt = -1;
        bool encontrada = false;

        pthread_mutex_lock(&mutex_listado_cpus);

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
        if (cpu->estado == CPU_EJECUTANDO && cpu->pcb != NULL && cpu->pcb->PID == victima->PID)
        {
            cpu->desalojo_pendiente = true;
            cpu->motivo_interrupcion = motivo;
            fd_interrupt = cpu->fd_interrupt;
            encontrada = true;
        }
        pthread_mutex_unlock(&cpu->mutex);

        if (encontrada)
            break;
    }

    pthread_mutex_unlock(&mutex_listado_cpus);

    // La CPU pudo haber terminado o devuelto el proceso por otra vía mientras tanto.
    if (!encontrada)
        return;

    enviar_interupcion_a_proceso(fd_interrupt, victima->PID, motivo);
}

int interrumpir_todas_las_cpus(void)
{
    int interrumpidas = 0;

    pthread_mutex_lock(&mutex_listado_cpus);

    for (int i = 0; i < list_size(listado_cpus); i++)
    {
        t_cpu_context *cpu = list_get(listado_cpus, i);

        pthread_mutex_lock(&cpu->mutex);
        // Sólo las que están ejecutando instrucciones. Una CPU en CPU_EN_SYSCALL no
        // está tocando memoria: está esperando que el Scheduler le conteste.
        bool desalojar = cpu->estado == CPU_EJECUTANDO && cpu->pcb != NULL;
        uint32_t pid = desalojar ? cpu->pcb->PID : 0;
        int fd_interrupt = cpu->fd_interrupt;
        if (desalojar)
        {
            cpu->desalojo_pendiente = true;
            cpu->motivo_interrupcion = INT_COMPACTACION;
            interrumpidas++;
        }
        pthread_mutex_unlock(&cpu->mutex);

        // El envío va fuera de cpu->mutex: es I/O y no hace falta el lock.
        if (desalojar)
            enviar_interupcion_a_proceso(fd_interrupt, pid, INT_COMPACTACION);
    }

    pthread_mutex_unlock(&mutex_listado_cpus);

    return interrumpidas;
}

bool debe_ceder_por_prioridad(t_PCB *pcb)
{
    if (pcb == NULL || planificador == NULL ||
        planificador->algoritmo_actual != CMN ||
        !planificador->configuracion_algoritmo.cmn.desalojo_habilitado)
        return false;

    bool ceder = false;

    bloquear_listado_procesos();

    t_list *listos = obtener_lista_por_estado(LISTO);
    for (int i = 0; i < list_size(listos); i++)
    {
        t_PCB *candidato = list_get(listos, i);
        if (candidato != NULL && candidato->prioridad_heredada < pcb->prioridad_heredada)
        {
            ceder = true;
            break;
        }
    }

    desbloquear_listado_procesos();

    return ceder;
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

//==========================================================================================
// CPU
//==========================================================================================

// Devuelve el quantum que le toca al proceso, o 0 si su algoritmo no usa quantum.
// Unifica lo que antes estaba repartido entre ejecutar_rr() y ejecutar_cmn().
static int quantum_para(t_PCB *pcb)
{
    if (planificador == NULL)
        return 0;

    if (planificador->algoritmo_actual == RR)
        return planificador->configuracion_algoritmo.rr.quantum;

    if (planificador->algoritmo_actual == CMN)
    {
        config_tabla_CMN *cmn = &planificador->configuracion_algoritmo.cmn;
        if (cmn->cantidad_niveles_prioridad <= 0)
            return 0;

        // La prioridad viene del pseudocódigo, así que puede exceder la cantidad de
        // niveles configurados: se satura en el último nivel en vez de leer fuera del array.
        int nivel = (int)pcb->prioridad_heredada;
        if (nivel >= cmn->cantidad_niveles_prioridad)
            nivel = cmn->cantidad_niveles_prioridad - 1;

        if (cmn->algoritmos_por_nivel[nivel] == RR)
            return cmn->quantums_por_nivel[nivel];
    }

    return 0;
}

static void programar_quantum_si_corresponde(t_cpu_context *cpu, t_PCB *pcb)
{
    int quantum = quantum_para(pcb);
    if (quantum <= 0)
        return;

    t_interruption *interruption = malloc(sizeof(t_interruption));
    if (interruption == NULL)
        return;

    interruption->quantum = quantum;
    interruption->cpu = (struct t_cpu_context_s *)cpu;
    interruption->pid = pcb->PID;

    pthread_t hilo_espera_quantum;
    if (pthread_create(&hilo_espera_quantum, NULL, esperar_quantum, interruption) != 0)
    {
        free(interruption);
        return;
    }
    pthread_detach(hilo_espera_quantum);
}

void *loop_escuchar_cpu(void *arg)
{
    t_cpu_context *cpu = arg;

    while (1)
    {
        t_paquete *p = recibir_paquete_socket(cpu->fd_dispatch);

        if (!p)
        {
            // Se cayó la CPU. Antes esto hacía `continue` y giraba al 100% de CPU
            // para siempre sobre un socket muerto.
            log_error(logger, "## CPU %s desconectada", cpu->id_cpu ? cpu->id_cpu : "?");
            desregistrar_cpu(cpu);
            return NULL;
        }

        pthread_mutex_lock(&cpu->mutex);
        t_PCB *pcb = cpu->pcb;
        bool debia_desalojar = cpu->desalojo_pendiente;
        t_motivo_interrupcion motivo = cpu->motivo_interrupcion;
        cpu->desalojo_pendiente = false;
        cpu->motivo_interrupcion = INT_NINGUNA;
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
            // Simple confirmación: el proceso ya fue puesto en EJECUTANDO por el
            // planificador antes de mandar el despacho.
            break;

        case CPU_FINISH:
        {
            // La CPU manda [PID][motivo]; el motivo distingue un SEG_FAULT de una
            // caída de comunicación, que antes llegaban indistinguibles.
            liberar_cpu(cpu);
            finalizar_proceso(pcb, motivo_retorno_a_string(p));
            break;
        }

        case CHECK_INTERRUPT:
            // Un desalojo involuntario (compactación) devuelve el proceso al frente:
            // no llegó a consumir su turno.
            if (debia_desalojar && motivo == INT_COMPACTACION)
            {
                quitar_proceso_de_estado_por_pid(pcb->estado, pcb->PID);
                pcb->estado = LISTO;
                agregar_proceso_a_estado_al_frente(LISTO, pcb);
                log_info(logger, "## (%d) Pasa del estado EXEC al estado READY", pcb->PID);
            }
            else
            {
                cambiar_estado(pcb, LISTO);
                if (debia_desalojar && motivo == INT_QUANTUM)
                    log_info(logger, "## (%d) - Desalojado por fin de Quantum", pcb->PID);
            }

            liberar_cpu(cpu);

            // La confirmación va ANTES de cualquier cosa que pueda necesitar a Kernel
            // Memory: quien esté esperando los desalojos tiene tomado mutex_km_req, y
            // si nos bloqueáramos ahí antes de confirmar, se traba mutuamente.
            if (debia_desalojar && motivo == INT_COMPACTACION)
                notificar_desalojo_completado();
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

            pthread_mutex_lock(&cpu->mutex);
            cpu->estado = CPU_EN_SYSCALL;
            pthread_mutex_unlock(&cpu->mutex);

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
    // Busca por id, o crea el contexto si es el primero de los dos sockets en llegar.
    // Se llama SIEMPRE con mutex_listado_cpus tomado.
    static t_cpu_context *obtener_o_crear_cpu(const char *id_cpu)
{
    for (int i = 0; i < list_size(listado_cpus); i++)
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
    t_cpu_context *cpu = list_get(listado_cpus, i);
    if (cpu->id_cpu != NULL && strcmp(cpu->id_cpu, id_cpu) == 0)
        return cpu;
}

t_cpu_context *cpu = malloc(sizeof(t_cpu_context));
if (cpu == NULL)
    return NULL;

cpu->id_cpu = strdup(id_cpu);
cpu->fd_dispatch = -1;
cpu->fd_interrupt = -1;
cpu->estado = CPU_LIBRE;
cpu->pcb = NULL;
cpu->desalojo_pendiente = false;
cpu->motivo_interrupcion = INT_NINGUNA;
pthread_mutex_init(&cpu->mutex, NULL);

list_add(listado_cpus, cpu);
return cpu;
}

log_info(logger, "## CPU %s Conectada", cpu->id);
// Una CPU recién queda disponible cuando tiene sus DOS sockets: si se la despachara
// teniendo sólo el de despacho, no habría forma de interrumpirla después.
static void activar_cpu_si_esta_completa(t_cpu_context *cpu)
{
    if (cpu->fd_dispatch < 0 || cpu->fd_interrupt < 0)
        return;

    log_info(logger, "## CPU %s Conectada", cpu->id_cpu);

    pthread_t hilo_escucha;
    if (pthread_create(&hilo_escucha, NULL, loop_escuchar_cpu, cpu) != 0)
    {
        log_error(logger, "No se pudo crear el hilo de escucha para la CPU %s", cpu->id_cpu);
        return;
    }
    pthread_detach(hilo_escucha);

    notificar_planificador();
}

void registrar_cpu_dispatch(int fd, const char *id_cpu)
{
    pthread_mutex_lock(&mutex_listado_cpus);

    t_cpu_context *cpu = obtener_o_crear_cpu(id_cpu);
    if (cpu != NULL)
    {
        cpu->fd_dispatch = fd;
        activar_cpu_si_esta_completa(cpu);
    }

    pthread_mutex_unlock(&mutex_listado_cpus);
}

void registrar_cpu_interrupt(int fd, const char *id_cpu)
{
    pthread_mutex_lock(&mutex_listado_cpus);

    t_cpu_context *cpu = obtener_o_crear_cpu(id_cpu);
    if (cpu != NULL)
    {
        cpu->fd_interrupt = fd;
        activar_cpu_si_esta_completa(cpu);
    }

    pthread_mutex_unlock(&mutex_listado_cpus);
}

void desregistrar_cpu(t_cpu_context *cpu)
{
    pthread_mutex_lock(&mutex_listado_cpus);
    list_remove_element(listado_cpus, cpu);
    pthread_mutex_unlock(&mutex_listado_cpus);

    pthread_mutex_lock(&cpu->mutex);
    t_PCB *huerfano = cpu->pcb;
    cpu->pcb = NULL;
    cpu->estado = CPU_LIBRE;
    bool debia_desalojar = cpu->desalojo_pendiente;
    cpu->desalojo_pendiente = false;
    pthread_mutex_unlock(&cpu->mutex);

    // El proceso que estaba corriendo no tiene la culpa de que se haya caído la CPU:
    // vuelve al frente de LISTO para que lo tome otra.
    if (huerfano != NULL)
    {
        quitar_proceso_de_estado_por_pid(huerfano->estado, huerfano->PID);
        huerfano->estado = LISTO;
        agregar_proceso_a_estado_al_frente(LISTO, huerfano);
        log_info(logger, "## (%d) Vuelve a READY porque se cayó la CPU que lo ejecutaba", huerfano->PID);
    }

    // Si alguien estaba esperando su desalojo, esta CPU ya no va a contestar nunca.
    if (debia_desalojar)
        notificar_desalojo_completado();

    if (cpu->fd_dispatch >= 0)
        close(cpu->fd_dispatch);
    if (cpu->fd_interrupt >= 0)
        close(cpu->fd_interrupt);

    free(cpu->id_cpu);
    free(cpu);

    notificar_planificador();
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

        pthread_mutex_lock(&cpu->mutex);

        bool disponible = cpu->estado == CPU_LIBRE && cpu->fd_dispatch >= 0 && cpu->fd_interrupt >= 0;
        if (disponible)
            cpu->estado = CPU_EJECUTANDO; // se reserva ya para que nadie más la tome

        pthread_mutex_unlock(&cpu->mutex);

        if (disponible)
            return cpu;
    }

    return NULL;
}

void liberar_cpu(t_cpu_context *cpu)
{
    pthread_mutex_lock(&cpu->mutex);
    cpu->estado = CPU_LIBRE;
    cpu->pcb = NULL;
    pthread_mutex_unlock(&cpu->mutex);

    cpu->libre = true;
    cpu->pcb = NULL;
    // Fuera del lock: notificar_planificador() toma su propio mutex.
    notificar_planificador();
}

// Intenta despachar un proceso. Devuelve false cuando no hay más para hacer
// (ni CPU libre, ni proceso listo, o la planificación está pausada).
static bool intentar_despachar_uno(void)
{
    // Toda la selección va bajo mutex_listado_cpus, y el chequeo de pausa va DENTRO
    // de esa sección crítica: así no queda ventana entre que la compactación marca
    // la pausa y que nosotros elegimos CPU.
    pthread_mutex_lock(&mutex_listado_cpus);

    if (esta_pausado())
    {
        pthread_mutex_unlock(&mutex_listado_cpus);
        return false;
    }

    t_cpu_context *cpu = buscar_cpu_libre();
    if (cpu == NULL)
    {
        pthread_mutex_unlock(&mutex_listado_cpus);
        return false;
    }

    t_PCB *pcb = tomar_proximo_listo();
    if (pcb == NULL)
    {
        pthread_mutex_lock(&cpu->mutex);
        cpu->estado = CPU_LIBRE;
        pthread_mutex_unlock(&cpu->mutex);

        pthread_mutex_unlock(&mutex_listado_cpus);
        return false;
    }

    pthread_mutex_lock(&cpu->mutex);
    cpu->pcb = pcb;
    cpu->estado = CPU_EJECUTANDO;
    int fd_dispatch = cpu->fd_dispatch;
    pthread_mutex_unlock(&cpu->mutex);

    // El proceso ya salió de LISTO en tomar_proximo_listo(); se lo marca EJECUTANDO
    // antes de mandarlo porque el despacho no espera confirmación.
    mover_a_estado(pcb, EJECUTANDO);

    pthread_mutex_unlock(&mutex_listado_cpus);

    enviar_proceso_a_ejecutar(fd_dispatch, pcb);
    programar_quantum_si_corresponde(cpu, pcb);

    return true;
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
    (void)arg;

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
        // Antes esto era un busy-wait: dos `continue` sin sleep girando al 100% de CPU.
        esperar_trabajo();

        while (intentar_despachar_uno())
            ;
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

// FIFO no tiene función propia: es tomar_proximo_listo() sobre una lista sin ordenar,
// y eso ya lo hace intentar_despachar_uno().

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

    t_cpu_context *cpu = (t_cpu_context *)interruption_config->cpu;
    uint32_t pid = interruption_config->pid;
    free(interruption_config);

    void ejecutar_rr(t_cpu_context * cpu)
    {
        // Tomo el proceso del estado LISTO y lo envío a la CPU para que se ejecute
        t_PCB *pcb_enviado = monitor_enviar_a_cpu(cpu->fd);

        // Si el proceso fue enviado a la cpu ejecuto un hilo que espera el quantum para enviar una interrupción al proceso si este no terminó de ejecutarse
        if (pcb_enviado != NULL)
        {
            // Creo un hilo que espera el quantum para enviar una interrupción al proceso si este no terminó de ejecutarse
            t_interruption *interruption = malloc(sizeof(t_interruption));

            interruption->quantum = planificador->configuracion_algoritmo.rr.quantum;
            interruption->cpu = cpu;
            interruption->proceso_ejecutando = pcb_enviado;

            pthread_t hilo_espera_quantum;
            pthread_create(&hilo_espera_quantum, NULL, esperar_quantum, interruption);
            pthread_detach(hilo_espera_quantum);
            // Se valida contra el PID, no contra el estado del PCB: si la CPU ya pasó a otro
            // proceso, este timer quedó viejo y se descarta solo. Eso evita tener que
            // cancelar hilos, y evita leer un PCB que puede haber cambiado de estado.
            pthread_mutex_lock(&cpu->mutex);
            bool sigue_vigente = cpu->estado == CPU_EJECUTANDO &&
                                 cpu->pcb != NULL &&
                                 cpu->pcb->PID == pid &&
                                 !cpu->desalojo_pendiente;
            int fd_interrupt = cpu->fd_interrupt;
            if (sigue_vigente)
            {
                cpu->desalojo_pendiente = true;
                cpu->motivo_interrupcion = INT_QUANTUM;
            }
            pthread_mutex_unlock(&cpu->mutex);

            if (sigue_vigente)
                enviar_interupcion_a_proceso(fd_interrupt, pid, INT_QUANTUM);

            return NULL;
        }

        //==========================================================================================
        // CMN
        //==========================================================================================

        t_algoritmo_planificacion convertir_string_a_algoritmo(char *string)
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

        t_planificador inicializar_cmn(t_config * config)
        {
            t_planificador planificador;
            planificador.algoritmo_actual = CMN;
            config_tabla_CMN *cmn = &planificador.configuracion_algoritmo.cmn;

            char **queues_algorithms = config_get_array_value(
                config,
                "QUEUES_ALGORITHMS");

            char **quantums = config_get_array_value(
                config,
                "QUANTUM_PER_LEVEL");

            int cantidad = 0;
            while (queues_algorithms[cantidad] != NULL)
            {
                cantidad++;
            }

            cmn->desalojo_habilitado = strcmp(
                                           config_get_string_value(config, "QUEUE_PREEMPTION"),
                                           "TRUE") == 0;
            cmn->cantidad_niveles_prioridad = cantidad;
            cmn->algoritmos_por_nivel = malloc(sizeof(t_algoritmo_planificacion) * cantidad);
            cmn->quantums_por_nivel = malloc(sizeof(int) * cantidad);

            for (int i = 0; i < cantidad; i++)
            {
                cmn->algoritmos_por_nivel[i] =
                    convertir_string_a_algoritmo(
                        queues_algorithms[i]);

                cmn->quantums_por_nivel[i] =
                    string_a_entero(
                        quantums[i]);
            }

            return planificador;
        }

        bool comparar_prioridad(void *a, void *b)
        {
            t_PCB *pcb_a = (t_PCB *)a;
            t_PCB *pcb_b = (t_PCB *)b;

            // OJO: el <= tiene que seguir siendo NO ESTRICTO. list_sort de commons es un merge
            // sort que, ante un empate, deja primero al elemento de la mitad izquierda (o sea,
            // al mas viejo) solo si el comparador devuelve true en el empate. Cambiarlo por <
            // invierte los empates en silencio y rompe el desempate por antiguedad del que
            // depende intentar_desuspender_procesos().
            return pcb_a->prioridad_heredada <= pcb_b->prioridad_heredada;
        }

        void ejecutar_cmn(t_cpu_context * cpu)
        {
            t_PCB *pcb_enviado = monitor_enviar_a_cpu(cpu->fd);

            if (pcb_enviado != NULL && planificador
                                               ->configuracion_algoritmo.cmn.algoritmos_por_nivel[pcb_enviado->prioridad_heredada] == RR)
            {
                t_interruption *interruption = malloc(sizeof(t_interruption));

                interruption->quantum = planificador->configuracion_algoritmo.cmn.quantums_por_nivel[pcb_enviado->prioridad_heredada];
                interruption->cpu = cpu;
                interruption->proceso_ejecutando = pcb_enviado;

                pthread_t hilo_espera_quantum;
                pthread_create(&hilo_espera_quantum, NULL, esperar_quantum, interruption);
                pthread_detach(hilo_espera_quantum);
            }
        }
