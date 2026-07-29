// C8: SEG_FAULT falsos por hot-plug de Memory Stick.
//
// La CPU arranca conociendo 1 stick. Kernel Memory asigna un segmento en el rango de un
// stick que se enchufó después. Antes la MMU no lo conocía y devolvía SEG_FAULT sobre una
// dirección perfectamente válida, matando al proceso. Ahora re-pide el layout una vez y
// traduce bien.
#include <stdio.h>
#include <commons/log.h>
#include "mmu.h"

t_log *logger;

static int veces_refrescado = 0;
static bool hay_stick_nuevo = false;

static t_stick_info *stick(int id, uint32_t inicio, uint32_t tam, int fd)
{
    t_stick_info *s = malloc(sizeof(t_stick_info));
    s->stick_id = id;
    s->fd = fd;
    s->inicio_global = inicio;
    s->tamano = tam;
    return s;
}

// Simula el refresco real: re-pide el layout y, si apareció un stick nuevo, lo agrega
// conservando el socket del que ya tenía.
static bool refresco_de_prueba(void)
{
    veces_refrescado++;

    if (!hay_stick_nuevo)
        return false; // Kernel Memory sigue reportando lo mismo

    t_list *nuevo = list_create();
    list_add(nuevo, stick(0, 0, 256, mmu_fd_de_stick(0))); // se reusa el fd
    list_add(nuevo, stick(1, 256, 256, 601));              // el recién enchufado
    mmu_actualizar_sticks(nuevo);
    return true;
}

static int fallos = 0;
static void afirmar(int cond, const char *caso)
{
    printf("  %-6s %s\n", cond ? "ok" : "FALLO", caso);
    if (!cond) fallos++;
}

int main(void)
{
    logger = log_create("logs/test_hotplug.log", "test", false, LOG_LEVEL_ERROR);

    // La CPU arranca con un solo stick de 256 bytes: espacio global [0, 256).
    t_list *inicial = list_create();
    list_add(inicial, stick(0, 0, 256, 600));
    mmu_init(inicial, 128);
    mmu_set_refresco_layout(refresco_de_prueba);

    // Kernel Memory le dio al proceso un segmento en base 300: cae en el stick que esta
    // CPU todavía no conoce.
    t_segmento tabla[] = {{.pid = 5, .id_segmento = 0, .base = 300, .tamanio = 64}};
    t_PCB pcb = {0};
    pcb.PID = 5;
    pcb.tabla_segmentos.entradas = tabla;
    pcb.tabla_segmentos.cantidad = 1;

    printf("A) Todavia no hay stick nuevo: la direccion de verdad no existe\n");
    t_resultado_traduccion r = mmu_traducir(&pcb, 0, 4);
    afirmar(r.status == MMU_SEG_FAULT, "SEG_FAULT correcto");
    afirmar(veces_refrescado == 1, "se intento refrescar exactamente una vez");
    liberar_resultado_traduccion(&r);

    printf("B) Se enchufa un Memory Stick y Kernel Memory asigna ahi\n");
    hay_stick_nuevo = true;
    veces_refrescado = 0;

    r = mmu_traducir(&pcb, 0, 4);
    afirmar(r.status == MMU_OK, "ya NO da SEG_FAULT: la traduccion funciona");
    afirmar(veces_refrescado == 1, "refresco una sola vez, sin loopear");

    if (r.status == MMU_OK)
    {
        t_rango_fisico *rango = list_get(r.rangos, 0);
        afirmar(rango->stick_id == 1, "cae en el stick 1, el recien enchufado");
        afirmar(rango->direccion_fisica == 44, "offset local 44 (300 - 256)");
        afirmar(rango->direccion_global == 300, "direccion global 300, la que se loguea");
        afirmar(rango->fd == 601, "el rango trae el socket del stick 1");
    }
    liberar_resultado_traduccion(&r);

    printf("C) Segundo acceso a la misma direccion\n");
    veces_refrescado = 0;
    r = mmu_traducir(&pcb, 4, 4);
    afirmar(r.status == MMU_OK, "traduce bien");
    afirmar(veces_refrescado == 0, "no vuelve a pedir el layout: ya lo conoce");
    liberar_resultado_traduccion(&r);

    printf("D) Un acceso realmente invalido sigue siendo SEG_FAULT\n");
    r = mmu_traducir(&pcb, 128, 4); // segmento 1: el proceso no lo tiene
    afirmar(r.status == MMU_SEG_FAULT, "segmento inexistente -> SEG_FAULT");
    liberar_resultado_traduccion(&r);

    r = mmu_traducir(&pcb, 62, 4); // desplaz 62 + 4 > 64
    afirmar(r.status == MMU_SEG_FAULT, "se pasa del limite del segmento -> SEG_FAULT");
    liberar_resultado_traduccion(&r);

    printf("\n%s (%d fallos)\n", fallos == 0 ? "TODO OK" : "HAY FALLOS", fallos);
    mmu_destroy();
    log_destroy(logger);
    return fallos == 0 ? 0 : 1;
}
