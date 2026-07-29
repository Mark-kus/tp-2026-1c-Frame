// C3: atender_stick() se quedaba con `char *ip = args->ip` y después hacía free(args).
// Como `ip` es un array DENTRO de la struct, el puntero quedaba colgando y agregar_stick()
// registraba basura como IP del Memory Stick.
//
// Se compila con AddressSanitizer: con el bug, el string_duplicate() de agregar_stick()
// lee memoria liberada y ASan aborta. Verificado en su momento contra la versión con el
// bug: "heap-use-after-free ... in string_duplicate <- agregar_stick".
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <pthread.h>
#include <commons/log.h>
#include "atender_stick.h"
#include "gestor_sticks.h"

t_log *logger;

#define IP_ESPERADA "192.168.1.77"
#define PUERTO_ESPERADO 35423
t_list *tabla_de_sticks = NULL;
int fd_scheduler = -1; // "Scheduler no conectado": evita necesitar un socket real

// --- Stubs -----------------------------------------------------------------
void wait_fd_scheduler(void) {}
void signal_fd_scheduler(void) {}
int enviar_ok_memoria(int fd) { (void)fd; return 1; }

int enviar_y_eliminar_paquete(int fd, op_code c, void *stream, uint32_t size)
{
    (void)fd; (void)c; (void)size;
    free(stream);
    return 1;
}

void eliminar_paquete(t_paquete *p)
{
    if (p == NULL) return;
    if (p->buffer) { free(p->buffer->stream); free(p->buffer); }
    free(p);
}

// Primera llamada: el stick informa su tamaño. Después se queda quieto, para que la tabla
// no se desarme por la desconexión y el main pueda inspeccionarla.
t_paquete *recibir_paquete_socket(int fd)
{
    (void)fd;
    static int llamada = 0;

    if (llamada++ == 0)
    {
        // Payload real de OP_AGREGAR_STICK: [uint32 tamanio][uint32 puerto_escucha].
        t_paquete *p = malloc(sizeof(t_paquete));
        p->codigo_operacion = OP_AGREGAR_STICK;
        p->buffer = malloc(sizeof(t_buffer));
        p->buffer->size = sizeof(uint32_t) * 2;
        p->buffer->stream = malloc(sizeof(uint32_t) * 2);
        uint32_t datos[2] = {1024, PUERTO_ESPERADO};
        memcpy(p->buffer->stream, datos, sizeof(datos));
        return p;
    }

    for (;;)
        sleep(3600);
    return NULL;
}

static int fallos = 0;

static void afirmar(int cond, const char *caso)
{
    printf("  %-6s %s\n", cond ? "ok" : "FALLO", caso);
    if (!cond) fallos++;
}

int main(void)
{
    logger = log_create("logs/test_stick_ip.log", "test", false, LOG_LEVEL_ERROR);
    tabla_de_sticks = inicializar_tabla_sticks();

    // Igual que lo arma kernel_memory/src/main.c al aceptar la conexión del stick.
    t_stick_args *args = malloc(sizeof(t_stick_args));
    args->fd = 777;
    args->puerto = PUERTO_ESPERADO;
    snprintf(args->ip, sizeof(args->ip), "%s", IP_ESPERADA);

    pthread_t hilo;
    pthread_create(&hilo, NULL, atender_stick, args);

    usleep(200 * 1000); // que procese el OP_AGREGAR_STICK

    printf("El Memory Stick se registra con IP %s\n", IP_ESPERADA);

    t_stick *stick = buscar_stick_por_fd(tabla_de_sticks, 777);
    afirmar(stick != NULL, "el stick quedo registrado en la tabla");

    if (stick != NULL)
    {
        afirmar(strcmp(stick->ip, IP_ESPERADA) == 0, "la IP registrada es la correcta");
        if (strcmp(stick->ip, IP_ESPERADA) != 0)
            printf("         esperaba '%s', quedo '%s'\n", IP_ESPERADA, stick->ip);

        afirmar(stick->puerto == PUERTO_ESPERADO, "el puerto registrado es el correcto");
        afirmar(stick->tamanio == 1024, "el tamanio informado se registro bien");
        afirmar(stick->base_global == 0, "es el primer stick, base global 0");
    }

    printf("\n%s (%d fallos)\n", fallos == 0 ? "TODO OK" : "HAY FALLOS", fallos);
    log_destroy(logger);
    return fallos == 0 ? 0 : 1;
}
