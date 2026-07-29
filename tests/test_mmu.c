// C2 + P1: la MMU tiene que buscar el segmento por su ID, no indexar por posición.
//
// Escenario tomado de MEMORIA_PRE_1.prc (prueba de la cátedra, con SEGMENT_MAX_SIZE=128):
// el proceso crea los segmentos 0..3, libera el 0 y el 2, y crea el 4. Kernel Memory le
// manda entonces la tabla [1, 3, 4]: rala, sin relación entre posición e id.
//
// Con el código viejo (list_get sobre lo que en realidad era un array crudo, indexando
// por num_seg) el segmento 1 devolvía el 3, y los segmentos 3 y 4 daban SEG_FAULT siendo
// perfectamente válidos.
#include <stdio.h>
#include <string.h>
#include <commons/log.h>
#include <commons/collections/list.h>
#include "mmu.h"

t_log *logger;

static int fallos = 0;

static void chequear_ok(t_PCB *pcb, uint32_t dir_logica, uint32_t tam,
                        int stick_esperado, uint32_t fisica_esperada, const char *caso)
{
    t_resultado_traduccion r = mmu_traducir(pcb, dir_logica, tam);
    if (r.status != MMU_OK)
    {
        printf("  FALLO  %-42s esperaba OK y dio SEG_FAULT\n", caso);
        fallos++;
        return;
    }
    t_rango_fisico *primero = list_get(r.rangos, 0);
    if (primero->stick_id != stick_esperado || primero->direccion_fisica != fisica_esperada)
    {
        printf("  FALLO  %-42s esperaba stick %d dir %u, dio stick %d dir %u\n",
               caso, stick_esperado, fisica_esperada, primero->stick_id, primero->direccion_fisica);
        fallos++;
    }
    else
    {
        printf("  ok     %-42s -> stick %d dir %u\n", caso, primero->stick_id, primero->direccion_fisica);
    }
    liberar_resultado_traduccion(&r);
}

static void chequear_segfault(t_PCB *pcb, uint32_t dir_logica, uint32_t tam, const char *caso)
{
    t_resultado_traduccion r = mmu_traducir(pcb, dir_logica, tam);
    if (r.status != MMU_SEG_FAULT)
    {
        printf("  FALLO  %-42s esperaba SEG_FAULT y tradujo\n", caso);
        fallos++;
    }
    else
    {
        printf("  ok     %-42s -> SEG_FAULT (correcto)\n", caso);
    }
    liberar_resultado_traduccion(&r);
}

static t_stick_info *stick(int id, uint32_t inicio, uint32_t tam)
{
    t_stick_info *s = malloc(sizeof(t_stick_info));
    s->stick_id = id;
    s->fd = 700 + id;
    s->inicio_global = inicio;
    s->tamano = tam;
    return s;
}

int main(void)
{
    logger = log_create("logs/test_mmu.log", "test", false, LOG_LEVEL_ERROR);

    // Dos sticks de 256 para probar también el reparto de una lectura entre sticks.
    t_list *sticks = list_create();
    list_add(sticks, stick(0, 0, 256));
    list_add(sticks, stick(1, 256, 256));
    mmu_init(sticks, 128);

    // Tabla tal como la manda Kernel Memory tras los MEM_FREE: sólo segmentos vivos.
    t_segmento tabla[] = {
        {.pid = 7, .id_segmento = 1, .base = 32, .tamanio = 32},
        {.pid = 7, .id_segmento = 3, .base = 96, .tamanio = 32},
        {.pid = 7, .id_segmento = 4, .base = 240, .tamanio = 128},
    };

    t_PCB pcb = {0};
    pcb.PID = 7;
    pcb.tabla_segmentos.entradas = tabla;
    pcb.tabla_segmentos.cantidad = 3;

    printf("Escenario MEMORIA_PRE_1.prc  (tabla viva: ids 1, 3, 4)\n");

    // Los tres MOV_IN del final del script.
    chequear_ok(&pcb, 128, 4, 0, 32,  "SI=128 -> segmento 1, desp 0");
    chequear_ok(&pcb, 384, 4, 0, 96,  "SI=384 -> segmento 3, desp 0");
    chequear_ok(&pcb, 512, 4, 0, 240, "SI=512 -> segmento 4, desp 0");

    // Los liberados tienen que seguir dando SEG_FAULT.
    chequear_segfault(&pcb, 0,   4, "SI=0   -> segmento 0 liberado");
    chequear_segfault(&pcb, 256, 4, "SI=256 -> segmento 2 liberado");

    // Límite del segmento: desp 30 + 4 bytes > 32.
    chequear_segfault(&pcb, 128 + 30, 4, "SI=158 -> se pasa del limite del seg 1");
    chequear_ok(&pcb, 128 + 28, 4, 0, 60, "SI=156 -> ultimo acceso valido del seg 1");

    // Segmento 4: base 240, tam 128 -> cruza el borde del stick 0 (256).
    t_resultado_traduccion r = mmu_traducir(&pcb, 512, 32);
    if (r.status == MMU_OK && list_size(r.rangos) == 2)
    {
        t_rango_fisico *a = list_get(r.rangos, 0);
        t_rango_fisico *b = list_get(r.rangos, 1);
        printf("  ok     %-42s -> stick %d dir %u (%u b) + stick %d dir %u (%u b)\n",
               "SI=512 tam 32 -> se reparte en 2 sticks",
               a->stick_id, a->direccion_fisica, a->tamano,
               b->stick_id, b->direccion_fisica, b->tamano);
    }
    else
    {
        printf("  FALLO  %-42s esperaba 2 rangos\n", "SI=512 tam 32 -> se reparte en 2 sticks");
        fallos++;
    }
    liberar_resultado_traduccion(&r);

    printf("\n%s (%d fallos)\n", fallos == 0 ? "TODO OK" : "HAY FALLOS", fallos);
    mmu_destroy();
    log_destroy(logger);
    return fallos == 0 ? 0 : 1;
}
