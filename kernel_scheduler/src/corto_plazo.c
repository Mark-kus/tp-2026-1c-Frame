#include "corto_plazo.h"

int planificador_de_string_a_enum(const char *codigo)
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

char* planificador_de_enum_a_string(int codigo)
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
    int cantidad = 0;

    while (array[cantidad] != NULL){
        cantidad++;
    }

    return cantidad;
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

t_planificador inicializar_fifo(t_config *config)
{
    t_planificador planificador;

    planificador.algoritmo_actual = FIFO;
    planificador.cola_de_procesos = list_create();

    memset(
        &planificador.configuracion_algoritmo.fifo,
        0,
        sizeof(config_cola_FIFO)
    );

    return planificador;
}

t_planificador inicializar_rr(t_config *config)
{
    int quantum = config_get_int_value(config, "RR_QUANTUM");
    
    t_planificador planificador;
    planificador.algoritmo_actual = RR;
    planificador.cola_de_procesos = list_create();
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
    planificador.cola_de_procesos = list_create();

    config_tabla_CMN *tabla = &planificador.configuracion_algoritmo.cmn;
    tabla->cantidad_niveles_prioridad = cantidad_colas;
    tabla->desalojo_habilitado = queue_preemption;
    tabla->colas = malloc(sizeof(config_cola_CMN)* cantidad_colas);

    for (int i = 0; i < cantidad_colas; i++)
    {
        config_cola_CMN *cola = &tabla->colas[i];

        cola->nivel_de_prioridad = i;
        cola->algoritmo_de_la_cola = planificador_de_string_a_enum(queues_algorithms[i]);
        if (cola->algoritmo_de_la_cola== RR)
        {
            cola->config.rr.quantum = atoi(quantum_per_level[i]);
        }
    }

    return planificador;
}

void destruir_planificador(t_planificador* planificador)
{
    if (planificador == NULL)
        return;

    // Liberar configuración específica
    switch (planificador->algoritmo_actual)
    {
        case CMN:
            free(
                planificador
                    ->configuracion_algoritmo
                    .cmn
                    .colas
            );
            planificador
                ->configuracion_algoritmo
                .cmn
                .colas = NULL;
            break;

        case FIFO:
        case RR:
            break;
    }

    // Liberar lista de procesos
    if (planificador->cola_de_procesos != NULL)
    {
        list_destroy(planificador->cola_de_procesos);
        planificador->cola_de_procesos = NULL;
    }
}

/*
    TODO: Implementar funciones para solicitar contexto, liberar contexto, ejecutar cada algoritmo y desalojar procesos.
*/

void solicitar_contexto_proceso(t_PCB *pcb)
{
    // Implementación para solicitar el contexto de un proceso
}

void enviar_contexto_proceso(t_PCB *pcb)
{
    // Implementación para enviar el contexto de un proceso
}

void liberar_contexto_proceso(t_PCB *pcb)
{
    // Implementación para liberar el contexto de un proceso
}

void ejecutar_fifo()
{
    // Implementación del algoritmo FIFO
}

void ejecutar_rr()
{
    // Implementación del algoritmo Round Robin
}

void ejecutar_cmn()
{
    // Implementación del algoritmo CMN
}

void desalojar_proceso(t_PCB *pcb, t_planificador *planificador)
{
    // Implementación para desalojar un proceso
}