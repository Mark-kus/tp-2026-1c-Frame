// C5: el timer de quantum guarda un puntero crudo al t_cpu_context y lo usa recién
// DESPUÉS de dormir. Si la CPU se desconecta en esa ventana, el viejo desregistrar_cpu()
// hacía free(cpu) y esperar_quantum() escribía sobre memoria liberada.
//
// Se compila con AddressSanitizer: si el use-after-free ocurre, ASan aborta el proceso.
// Verificado en su momento contra la versión con el bug: ASan reportaba
// "heap-use-after-free ... in esperar_quantum".
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <commons/log.h>
#include "corto_plazo.h"
#include "syscalls.h"

t_log *logger;
t_list *listado_cpus = NULL;
static t_planificador plani;
t_planificador *planificador = &plani;

// --- Stubs de los módulos que no queremos linkear --------------------------
void atender_syscall(t_cpu_context *c, t_PCB *p, t_solicitud_syscall *s) { (void)c; (void)p; (void)s; }
t_solicitud_syscall *deserializar_syscall(t_buffer *b) { (void)b; return NULL; }
void destruir_solicitud_syscall(t_solicitud_syscall *s) { (void)s; }
void finalizar_proceso(t_PCB *p, const char *m) { (void)p; (void)m; }
int string_a_entero(char *t) { (void)t; return 0; }

void eliminar_paquete(t_paquete *p) { (void)p; }
int enviar_y_eliminar_paquete(int fd, op_code c, void *stream, uint32_t size)
{
    (void)fd; (void)c; (void)size;
    free(stream); // el contrato real es que toma ownership
    return 1;
}

// El hilo de escucha de la CPU se queda parado acá: en este test la desconexión la
// dispara el main a mano, para poder controlar el momento exacto.
t_paquete *recibir_paquete_socket(int fd)
{
    (void)fd;
    for (;;)
        sleep(3600);
    return NULL;
}

static int fallos = 0;

static void afirmar(int cond, const char *caso)
{
    printf("  %-6s %s\n", cond ? "ok" : "FALLO", caso);
    if (!cond)
        fallos++;
}

static t_cpu_context *registrar_cpu_completa(const char *id, int fd_d, int fd_i)
{
    registrar_cpu_dispatch(fd_d, id);
    registrar_cpu_interrupt(fd_i, id);

    for (int i = 0; i < list_size(listado_cpus); i++)
    {
        t_cpu_context *cpu = list_get(listado_cpus, i);
        if (strcmp(cpu->id_cpu, id) == 0)
            return cpu;
    }
    return NULL;
}

int main(void)
{
    logger = log_create("logs/test_cpu_lifetime.log", "test", false, LOG_LEVEL_ERROR);
    plani.algoritmo_actual = FIFO;

    iniciar_cpus();
    listado_procesos_init();

    // fds falsos: nadie escribe en ellos (enviar_y_eliminar_paquete está stubeado) y
    // close() sobre un fd inválido simplemente falla, no rompe nada.
    t_cpu_context *cpu = registrar_cpu_completa("1", 900, 901);
    afirmar(cpu != NULL, "la CPU 1 quedo registrada con sus dos sockets");
    if (cpu == NULL)
        return 1;

    t_PCB pcb = {0};
    pcb.PID = 42;
    pcb.estado = EJECUTANDO;
    agregar_proceso_a_estado(EJECUTANDO, &pcb);

    pthread_mutex_lock(&cpu->mutex);
    cpu->pcb = &pcb;
    cpu->estado = CPU_EJECUTANDO;
    pthread_mutex_unlock(&cpu->mutex);

    printf("A) La CPU se cae mientras su quantum esta corriendo\n");

    t_interruption *it = malloc(sizeof(t_interruption));
    it->quantum = 300; // ms
    it->cpu = cpu;
    it->pid = 42;

    pthread_t hilo_quantum;
    pthread_create(&hilo_quantum, NULL, esperar_quantum, it);

    usleep(50 * 1000);     // el timer todavía está durmiendo
    desregistrar_cpu(cpu); // <-- con el código viejo, acá moría el contexto
    printf("  ...   CPU desconectada con el quantum en vuelo\n");

    pthread_join(hilo_quantum, NULL); // si hubo UAF, ASan ya abortó
    afirmar(1, "el timer vencio sin tocar memoria liberada");

    afirmar(pcb.estado == LISTO, "el proceso huerfano volvio a READY");

    printf("B) Una CPU desconectada no se despacha\n");
    afirmar(buscar_cpu_libre() == NULL, "buscar_cpu_libre() no devuelve la CPU caida");

    printf("C) La misma CPU reconecta\n");
    int antes = list_size(listado_cpus);
    t_cpu_context *recuperada = registrar_cpu_completa("1", 902, 903);
    afirmar(list_size(listado_cpus) == antes, "no se creo un contexto duplicado");
    afirmar(recuperada == cpu, "se reuso el mismo t_cpu_context");

    t_cpu_context *libre = buscar_cpu_libre();
    afirmar(libre == cpu, "tras reconectar vuelve a ser elegible");

    printf("\n%s (%d fallos)\n", fallos == 0 ? "TODO OK" : "HAY FALLOS", fallos);
    log_destroy(logger);
    return fallos == 0 ? 0 : 1;
}
