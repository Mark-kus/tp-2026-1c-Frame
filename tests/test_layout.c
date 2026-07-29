// C8: round-trip REAL del layout de Memory Sticks.
//
// Produce el payload con el serializador de Kernel Memory (gestor_sticks.c) y lo parsea
// con el parser de la CPU (main.c). Si alguno de los dos lados cambia el formato sin el
// otro, este test lo caza: es justo la clase de inconsistencia entre módulos que se
// escapa leyendo cada archivo por separado.
#include <stdio.h>
#include <string.h>
#include <commons/log.h>
#include <commons/config.h>

#include <structs.h>
#include <mensajes.h>

static void *payload_layout = NULL; // lo que produjo Kernel Memory
static uint32_t payload_size = 0;
static int conexiones_pedidas = 0;

// --- Stubs que necesita main.c de la CPU, ANTES de incluirlo ----------------
int crear_conexion(char *ip, char *puerto)
{
    (void)ip; (void)puerto;
    return 500 + (conexiones_pedidas++); // fd falso, no se usa
}
int _realizar_handshake_cliente(int fd, role_code rol) { (void)fd; (void)rol; return 0; }
int iniciar_servidor(char *puerto) { (void)puerto; return -1; }
int esperar_cliente(int s) { (void)s; return -1; }
char *config_get_required(t_config *c, char *k) { (void)c; (void)k; return "x"; }

int enviar_y_eliminar_paquete(int fd, op_code c, void *stream, uint32_t size)
{
    (void)fd; (void)c; (void)size;
    free(stream);
    return 1;
}
void eliminar_paquete(t_paquete *p)
{
    if (!p) return;
    if (p->buffer) { free(p->buffer->stream); free(p->buffer); }
    free(p);
}
// Devuelve siempre el payload que armó Kernel Memory.
t_paquete *recibir_paquete_socket(int fd)
{
    (void)fd;
    t_paquete *p = malloc(sizeof(t_paquete));
    p->codigo_operacion = OP_OK;
    p->buffer = malloc(sizeof(t_buffer));
    p->buffer->size = payload_size;
    p->buffer->stream = malloc(payload_size);
    memcpy(p->buffer->stream, payload_layout, payload_size);
    return p;
}

#include "ciclo_de_instruccion.h"
#include "contexto.h"
t_motivo_retorno ejecutar_ciclo(t_PCB *p, int a, int b) { (void)p; (void)a; (void)b; return MOTIVO_ERROR; }
int solicitar_contexto(int f, uint32_t pid, t_PCB *p) { (void)f; (void)pid; (void)p; return -1; }
int guardar_contexto(int f, t_PCB *p) { (void)f; (void)p; return -1; }
void devolver_proceso_al_scheduler(int f, uint32_t pid, t_motivo_retorno m) { (void)f; (void)pid; (void)m; }
void iniciar_listener_interrupciones(int fd) { (void)fd; }
void interrupt_drenar(void) {}
void interrupt_set_pid_actual(uint32_t pid) { (void)pid; }
void interrupt_clear_pid_actual(void) {}
int identificarse_como_cpu(int fd, const char *id) { (void)fd; (void)id; return 0; }

// El parser real de la CPU vive en main.c y es static: se incluye el .c entero,
// renombrando su main() para que no choque con el nuestro.
#define main main_de_la_cpu_no_usar
#include "main.c"
#undef main

#include "gestor_sticks.h"

t_list *tabla_de_sticks = NULL;

static int fallos = 0;
static void afirmar(int cond, const char *caso)
{
    printf("  %-6s %s\n", cond ? "ok" : "FALLO", caso);
    if (!cond) fallos++;
}

int main(void)
{
    logger = log_create("logs/test_layout.log", "test", false, LOG_LEVEL_ERROR);

    // 1) Kernel Memory registra tres sticks, en IPs y puertos distintos.
    tabla_de_sticks = inicializar_tabla_sticks();
    agregar_stick(tabla_de_sticks, "127.0.0.1",    35423, 256, 10);
    agregar_stick(tabla_de_sticks, "192.168.0.42", 35424, 512, 11);
    agregar_stick(tabla_de_sticks, "10.0.0.7",     35425, 128, 12);

    payload_layout = serializar_layout_sticks(tabla_de_sticks, &payload_size);
    afirmar(payload_layout != NULL, "Kernel Memory serializo el layout");

    // El paquete real lleva TAM_MAX adelante; se lo anteponemos como hace atender_cpu.
    uint32_t tam_max = 128;
    uint32_t total = sizeof(uint32_t) + payload_size;
    void *completo = malloc(total);
    memcpy(completo, &tam_max, sizeof(uint32_t));
    memcpy((char *)completo + sizeof(uint32_t), payload_layout, payload_size);
    free(payload_layout);
    payload_layout = completo;
    payload_size = total;

    // 2) La CPU lo parsea con su código real.
    printf("Round-trip: serializador de Kernel Memory -> parser de la CPU\n");
    uint32_t tam_max_leido = 0;
    t_list *remotos = solicitar_layout(999, &tam_max_leido);

    afirmar(remotos != NULL, "la CPU parseo el layout sin error");
    if (remotos == NULL) goto fin;

    afirmar(tam_max_leido == 128, "TAM_MAX_SEGMENTO llego bien");
    afirmar(list_size(remotos) == 3, "llegaron los 3 sticks");

    const char *ips[] = {"127.0.0.1", "192.168.0.42", "10.0.0.7"};
    const uint32_t puertos[] = {35423, 35424, 35425};
    const uint32_t tams[] = {256, 512, 128};

    for (int i = 0; i < 3 && i < list_size(remotos); i++)
    {
        t_stick_remoto *r = list_get(remotos, i);
        char caso[128];
        snprintf(caso, sizeof(caso), "stick %d: ip=%s puerto=%u tamanio=%u", i, r->ip, r->puerto, r->tamanio);
        afirmar(strcmp(r->ip, ips[i]) == 0 && r->puerto == puertos[i] && r->tamanio == tams[i], caso);
    }

    // 3) construir_layout() calcula bien las bases globales acumuladas.
    printf("Armado del layout de la MMU\n");
    mmu_init(list_create(), tam_max_leido);
    t_list *layout = construir_layout(remotos);
    afirmar(layout != NULL, "se armo el layout conectandose a los 3 sticks");

    if (layout != NULL)
    {
        t_stick_info *s0 = list_get(layout, 0);
        t_stick_info *s1 = list_get(layout, 1);
        t_stick_info *s2 = list_get(layout, 2);
        afirmar(s0->inicio_global == 0,   "stick 0 arranca en 0");
        afirmar(s1->inicio_global == 256, "stick 1 arranca en 256");
        afirmar(s2->inicio_global == 768, "stick 2 arranca en 768 (256+512)");
        afirmar(s0->fd != s1->fd && s1->fd != s2->fd, "cada stick tiene su propio socket");
        mmu_actualizar_sticks(layout);
    }

    // 4) Reusa los sockets ya abiertos en vez de reconectar.
    printf("Refresco: no se reconecta a los sticks que ya conocia\n");
    int conexiones_antes = conexiones_pedidas;
    t_list *remotos2 = solicitar_layout(999, &tam_max_leido);
    t_list *layout2 = construir_layout(remotos2);
    afirmar(conexiones_pedidas == conexiones_antes, "no se abrio ninguna conexion nueva");
    if (layout2) mmu_actualizar_sticks(layout2);
    list_destroy_and_destroy_elements(remotos2, destruir_stick_remoto);

    list_destroy_and_destroy_elements(remotos, destruir_stick_remoto);

fin:
    printf("\n%s (%d fallos)\n", fallos == 0 ? "TODO OK" : "HAY FALLOS", fallos);
    log_destroy(logger);
    return fallos == 0 ? 0 : 1;
}
