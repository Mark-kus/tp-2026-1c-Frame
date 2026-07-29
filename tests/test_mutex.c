// C6: un proceso que termina tiene que soltar los mutex que tenía tomados y salir de las
// colas de espera de los que estaba aguardando.
//
// Sin esto pasaban dos cosas: un mutex que moría tomado no se liberaba nunca y todos sus
// esperantes quedaban bloqueados para siempre; y un proceso TERMINADO que quedaba encolado
// podía recibir el mutex en un unlock posterior, con lo cual desbloquear_proceso() lo
// pasaba de TERMINADO a READY, resucitándolo.
//
// Se testea en negro, sólo por la API pública de mutex.c.
#include <stdio.h>
#include <commons/log.h>
#include "mutex.h"

t_log *logger;

// Stubs: mutex.c los toma de estado_procesos.c, que arrastra medio Scheduler.
void log_mutex_tomado(uint32_t pid, const char *nombre) { (void)pid; (void)nombre; }
void log_mutex_liberado(uint32_t pid, const char *nombre) { (void)pid; (void)nombre; }

static int fallos = 0;

static void afirmar(int condicion, const char *caso)
{
    printf("  %-6s %s\n", condicion ? "ok" : "FALLO", caso);
    if (!condicion)
        fallos++;
}

static t_PCB *proc(uint32_t pid, uint32_t prioridad)
{
    t_PCB *p = calloc(1, sizeof(t_PCB));
    p->PID = pid;
    p->prioridad_original = prioridad;
    p->prioridad_heredada = prioridad;
    return p;
}

int main(void)
{
    logger = log_create("logs/test_mutex.log", "test", false, LOG_LEVEL_ERROR);
    mutex_registro_init();

    t_PCB *p1 = proc(1, 5), *p2 = proc(2, 3), *p3 = proc(3, 4);
    t_PCB *p4 = proc(4, 5), *p5 = proc(5, 2), *p6 = proc(6, 9);

    // --- Caso A: el que muere tenía dos mutex tomados y gente esperando uno ---
    printf("A) El proceso que termina tenia mutex tomados\n");
    mutex_crear("M1");
    mutex_crear("M2");

    afirmar(mutex_lock("M1", p1) == true,  "p1 toma M1");
    afirmar(mutex_lock("M2", p1) == true,  "p1 toma M2");
    afirmar(mutex_lock("M1", p2) == false, "p2 queda esperando M1");
    afirmar(mutex_lock("M1", p3) == false, "p3 queda esperando M1");

    t_list *habilitados = mutex_liberar_todos_de(p1);
    afirmar(list_size(habilitados) == 1, "termina p1 -> habilita exactamente 1 proceso");
    afirmar(list_size(habilitados) == 1 && list_get(habilitados, 0) == p2,
            "el habilitado es p2 (el primero que lo pidio)");
    list_destroy(habilitados);

    // M2 no tenía esperantes: tiene que haber quedado libre, no tomado por un muerto.
    afirmar(mutex_lock("M2", p6) == true, "M2 quedo libre y p6 lo puede tomar");

    // M1 quedó en manos de p2, y p3 sigue en la cola.
    afirmar(mutex_unlock("M1", p2) == p3, "p2 libera M1 -> le toca a p3");

    // --- Caso B: el que muere estaba ESPERANDO (bug de resurrección) ---
    printf("B) El proceso que termina estaba encolado esperando\n");
    mutex_crear("M3");

    afirmar(mutex_lock("M3", p4) == true,  "p4 toma M3");
    afirmar(mutex_lock("M3", p5) == false, "p5 queda esperando M3");

    t_list *ninguno = mutex_liberar_todos_de(p5);
    afirmar(list_size(ninguno) == 0, "termina p5 (no era duenio) -> no habilita a nadie");
    list_destroy(ninguno);

    // Sin el fix, este unlock devolvía a p5 y el caller lo pasaba de TERMINADO a READY.
    afirmar(mutex_unlock("M3", p4) == NULL,
            "p4 libera M3 -> NO se le entrega al terminado p5");

    printf("\n%s (%d fallos)\n", fallos == 0 ? "TODO OK" : "HAY FALLOS", fallos);

    free(p1); free(p2); free(p3); free(p4); free(p5); free(p6);
    log_destroy(logger);
    return fallos == 0 ? 0 : 1;
}
