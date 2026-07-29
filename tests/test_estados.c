// C4: la transición de estado tiene que ser atómica.
//
// Invariante: en todo momento, cada PCB está en EXACTAMENTE una lista de estado, y su
// campo pcb->estado coincide con la lista en la que está.
//
// Con el código viejo (pcb->estado escrito afuera del lock y después de insertar) este
// invariante se rompía: había una ventana en la que el PCB ya estaba publicado en la cola
// nueva con el campo diciendo el estado anterior. Verificado en su momento: ~60.000
// violaciones con el código viejo, 0 con el arreglado.
#include <stdio.h>
#include <pthread.h>
#include <stdatomic.h>
#include <commons/log.h>
#include "estado_procesos.h"

t_log *logger;

// --- Stubs de corto_plazo.c (no queremos levantar el planificador entero) ---
static t_planificador planificador_cmn;
t_planificador *planificador = &planificador_cmn;
t_list *listado_cpus = NULL;

void lanzar_chequeo_desalojo_cmn(t_PCB *pcb) { (void)pcb; }

bool comparar_prioridad(void *a, void *b)
{
    return ((t_PCB *)a)->prioridad_heredada <= ((t_PCB *)b)->prioridad_heredada;
}

#define HILOS 8
#define VUELTAS 20000

static t_PCB pcbs[HILOS];
static atomic_int violaciones = 0;
static atomic_int seguir_verificando = 1;

static const t_estado_proceso TODOS[] = {
    NUEVO, LISTO, EJECUTANDO, BLOQUEADO,
    SUSPENDIDO_LISTO, SUSPENDIDO_BLOQUEADO, TERMINADO};

static void verificar_invariante(void)
{
    int apariciones[HILOS] = {0};

    bloquear_listado_procesos();

    for (size_t e = 0; e < sizeof(TODOS) / sizeof(TODOS[0]); e++)
    {
        t_estado_proceso estado = TODOS[e];
        t_list *lista = obtener_lista_por_estado(estado);

        for (int i = 0; i < list_size(lista); i++)
        {
            t_PCB *pcb = list_get(lista, i);

            if (pcb->estado != estado)
            {
                if (atomic_fetch_add(&violaciones, 1) < 3)
                    printf("  VIOLACION: PID %u esta en la lista %s pero su campo dice %s\n",
                           pcb->PID, estado_to_string(estado), estado_to_string(pcb->estado));
            }
            apariciones[pcb->PID]++;
        }
    }

    desbloquear_listado_procesos();

    for (int i = 0; i < HILOS; i++)
    {
        if (apariciones[i] != 1)
        {
            if (atomic_fetch_add(&violaciones, 1) < 3)
                printf("  VIOLACION: PID %d aparece en %d listas (deberia ser 1)\n", i, apariciones[i]);
        }
    }
}

// Cada hilo pasea SU PCB por el ciclo de vida típico, mezclando las dos primitivas.
static void *castigar(void *arg)
{
    t_PCB *pcb = arg;

    for (int i = 0; i < VUELTAS; i++)
    {
        cambiar_estado(pcb, LISTO);
        cambiar_estado(pcb, EJECUTANDO);
        cambiar_estado(pcb, BLOQUEADO);
        cambiar_estado_al_frente(pcb, LISTO);
        cambiar_estado(pcb, EJECUTANDO);
        cambiar_estado(pcb, BLOQUEADO);
        cambiar_estado(pcb, SUSPENDIDO_BLOQUEADO);
        cambiar_estado(pcb, SUSPENDIDO_LISTO);
    }

    return NULL;
}

static void *verificador(void *arg)
{
    (void)arg;
    while (atomic_load(&seguir_verificando))
        verificar_invariante();
    return NULL;
}

int main(void)
{
    logger = log_create("logs/test_estados.log", "test", false, LOG_LEVEL_ERROR);

    planificador_cmn.algoritmo_actual = CMN; // el camino riesgoso: inserción ordenada
    listado_procesos_init();

    for (int i = 0; i < HILOS; i++)
    {
        pcbs[i].PID = i;
        pcbs[i].prioridad_original = i % 4;
        pcbs[i].prioridad_heredada = i % 4;
        pcbs[i].estado = NUEVO;
        agregar_proceso_a_estado(NUEVO, &pcbs[i]);
    }

    printf("Estres: %d hilos x %d vueltas, con un verificador en paralelo\n", HILOS, VUELTAS);

    pthread_t hilo_verificador;
    pthread_create(&hilo_verificador, NULL, verificador, NULL);

    pthread_t hilos[HILOS];
    for (int i = 0; i < HILOS; i++)
        pthread_create(&hilos[i], NULL, castigar, &pcbs[i]);
    for (int i = 0; i < HILOS; i++)
        pthread_join(hilos[i], NULL);

    atomic_store(&seguir_verificando, 0);
    pthread_join(hilo_verificador, NULL);

    verificar_invariante();

    // Sanity aparte: tomar_proximo_listo() + mover_a_estado() dejan el estado coherente.
    printf("Chequeo de tomar_proximo_listo() + mover_a_estado()\n");
    cambiar_estado(&pcbs[0], LISTO);
    t_PCB *tomado = tomar_proximo_listo();
    if (tomado == NULL)
    {
        printf("  FALLO  tomar_proximo_listo() devolvio NULL\n");
        atomic_fetch_add(&violaciones, 1);
    }
    else
    {
        mover_a_estado(tomado, EJECUTANDO);
        if (tomado->estado != EJECUTANDO)
        {
            printf("  FALLO  el estado no quedo en EJECUTANDO\n");
            atomic_fetch_add(&violaciones, 1);
        }
        else
        {
            printf("  ok     el proceso quedo en EJECUTANDO y en su lista\n");
        }
        verificar_invariante();
    }

    int total = atomic_load(&violaciones);
    printf("\n%s (%d violaciones del invariante)\n", total == 0 ? "TODO OK" : "HAY FALLOS", total);

    log_destroy(logger);
    return total == 0 ? 0 : 1;
}
