#include "syscalls.h"
#include "mutex.h"
#include "mediano_plazo.h"
#include "cliente_io.h"
#include <instrucciones.h>
#include <stdlib.h>
#include <string.h>

static void liberar_argumentos(char **argumentos, int cantidad)
{
    if (argumentos == NULL)
        return;

    for (int i = 0; i < cantidad; i++)
        free(argumentos[i]);

    free(argumentos);
}

void destruir_solicitud_syscall(t_solicitud_syscall *solicitud)
{
    if (solicitud == NULL)
        return;

    free(solicitud->nombre);
    liberar_argumentos(solicitud->argumentos, solicitud->cantidad_argumentos);
    free(solicitud);
}

// Lee un uint32_t del cursor si hay suficientes bytes restantes; avanza cursor y restante.
static int leer_uint32(char **cursor, uint32_t *restante, uint32_t *valor)
{
    if (*restante < sizeof(uint32_t))
        return -1;

    memcpy(valor, *cursor, sizeof(uint32_t));
    *cursor += sizeof(uint32_t);
    *restante -= sizeof(uint32_t);
    return 0;
}

// Lee `largo` bytes del cursor como string y le agrega el '\0'; avanza cursor y restante.
static char *leer_string(char **cursor, uint32_t *restante, uint32_t largo)
{
    if (*restante < largo)
        return NULL;

    char *str = malloc(largo + 1);
    if (str == NULL)
        return NULL;

    memcpy(str, *cursor, largo);
    str[largo] = '\0';

    *cursor += largo;
    *restante -= largo;
    return str;
}

t_solicitud_syscall *deserializar_syscall(t_buffer *buffer)
{
    if (buffer == NULL || buffer->stream == NULL || buffer->size < sizeof(uint32_t) * 3)
        return NULL;

    char *cursor = buffer->stream;
    uint32_t restante = buffer->size;

    uint32_t pid;
    if (leer_uint32(&cursor, &restante, &pid) == -1)
        return NULL;

    uint32_t largo_nombre;
    if (leer_uint32(&cursor, &restante, &largo_nombre) == -1)
        return NULL;

    char *nombre = leer_string(&cursor, &restante, largo_nombre);
    if (nombre == NULL)
        return NULL;

    uint32_t cantidad_argumentos;
    if (leer_uint32(&cursor, &restante, &cantidad_argumentos) == -1)
    {
        free(nombre);
        return NULL;
    }

    char **argumentos = NULL;
    if (cantidad_argumentos > 0)
    {
        argumentos = malloc(sizeof(char *) * cantidad_argumentos);
        if (argumentos == NULL)
        {
            free(nombre);
            return NULL;
        }

        for (uint32_t i = 0; i < cantidad_argumentos; i++)
        {
            uint32_t largo_arg;
            if (leer_uint32(&cursor, &restante, &largo_arg) == -1)
            {
                liberar_argumentos(argumentos, (int)i);
                free(nombre);
                return NULL;
            }

            argumentos[i] = leer_string(&cursor, &restante, largo_arg);
            if (argumentos[i] == NULL)
            {
                liberar_argumentos(argumentos, (int)i);
                free(nombre);
                return NULL;
            }
        }
    }

    t_solicitud_syscall *solicitud = malloc(sizeof(t_solicitud_syscall));
    if (solicitud == NULL)
    {
        liberar_argumentos(argumentos, (int)cantidad_argumentos);
        free(nombre);
        return NULL;
    }

    solicitud->pid = pid;
    solicitud->nombre = nombre;
    solicitud->argumentos = argumentos;
    solicitud->cantidad_argumentos = (int)cantidad_argumentos;

    return solicitud;
}

// Vuelve a despachar el mismo proceso a la misma CPU que hizo la llamada, sin
// pasar por la cola de LISTO ni liberar la CPU (MUTEX_CREATE/UNLOCK y, a
// futuro, las syscalls de memoria, no bloquean: el proceso sigue).
static void redespachar_mismo_cpu(t_cpu_context *cpu, t_PCB *pcb)
{
    enviar_proceso_a_ejecutar(cpu->fd, pcb);
}

static void manejar_exit(t_PCB *pcb)
{
    cambiar_estado(pcb, TERMINADO);
    log_info(logger, "## (%d) finalizó su ejecución con motivo de EXIT", pcb->PID);
}

static void manejar_mutex_create(t_PCB *pcb, t_solicitud_syscall *solicitud)
{
    if (solicitud->cantidad_argumentos < 1)
    {
        log_error(logger, "## (%d) MUTEX_CREATE sin nombre de mutex", pcb->PID);
        return;
    }

    mutex_crear(solicitud->argumentos[0]);
}

// Devuelve true si el proceso puede seguir ejecutando en la misma CPU (mutex
// libre, lo tomó); false si quedó bloqueado esperando (el caller decide
// bloquear el estado y liberar la CPU).
static bool manejar_mutex_lock(t_PCB *pcb, t_solicitud_syscall *solicitud)
{
    if (solicitud->cantidad_argumentos < 1)
    {
        log_error(logger, "## (%d) MUTEX_LOCK sin nombre de mutex", pcb->PID);
        return true;
    }

    return mutex_lock(solicitud->argumentos[0], pcb);
}

static void manejar_mutex_unlock(t_PCB *pcb, t_solicitud_syscall *solicitud)
{
    if (solicitud->cantidad_argumentos < 1)
    {
        log_error(logger, "## (%d) MUTEX_UNLOCK sin nombre de mutex", pcb->PID);
        return;
    }

    t_PCB *desbloqueado = mutex_unlock(solicitud->argumentos[0], pcb);
    if (desbloqueado != NULL)
    {
        // Pasa a LISTO: no necesariamente vuelve a la CPU que lo bloqueo, la
        // toma el planificador cuando haya una CPU libre.
        cambiar_estado(desbloqueado, LISTO);
    }
}

// Stub temporal para STDIN/STDOUT: aplica la transicion de estado correcta
// (BLOCK + timer de suspension via mediano_plazo) pero todavia no dispara el
// pedido real al modulo IO, porque necesitan leer/escribir la memoria del
// proceso via Kernel Memory (conexion todavia no expuesta). Eso queda para
// la proxima pasada.
static void manejar_io_pendiente(t_PCB *pcb, const char *nombre_syscall)
{
    log_warning(logger, "## (%d) IO real de %s todavía no implementada; el proceso queda en BLOCK",
                pcb->PID, nombre_syscall);
    bloquear_proceso(pcb);
}

// Args del hilo que espera el fin del SLEEP sin bloquear loop_escuchar_cpu.
typedef struct
{
    t_PCB *pcb;
    uint32_t tiempo_sleep;
} t_solicitud_sleep;

static void *hilo_sleep(void *arg)
{
    t_solicitud_sleep *info = arg;

    t_io_context *io = buscar_io_libre(ROLE_IO_SLEEP);
    if (io == NULL)
    {
        log_error(logger, "## (%d) No hay módulo IO de tipo SLEEP conectado/libre", info->pcb->PID);
        free(info);
        return NULL;
    }

    solicitar_sleep(io, info->pcb->PID, info->tiempo_sleep);
    liberar_io(io);

    // Vuelve a READY o SUSP. READY según corresponda (ya maneja el timer de
    // suspensión y el des-suspendido internamente).
    desbloquear_proceso(info->pcb);

    free(info);
    return NULL;
}

// SLEEP real: bloquea al proceso (BLOCK + timer de suspensión) y en un hilo
// aparte le pide al módulo IO de tipo SLEEP que espere el tiempo pedido; al
// terminar, desbloquea el proceso. El hilo separado evita que
// loop_escuchar_cpu se quede esperando la IO en vez de seguir escuchando a
// su CPU (que ya quedó libre para correr otro proceso mientras tanto).
static void manejar_sleep(t_PCB *pcb, t_solicitud_syscall *solicitud)
{
    if (solicitud->cantidad_argumentos < 1)
    {
        log_error(logger, "## (%d) SLEEP sin tiempo especificado", pcb->PID);
        cambiar_estado(pcb, LISTO);
        return;
    }

    uint32_t tiempo_sleep = (uint32_t)strtoul(solicitud->argumentos[0], NULL, 10);

    bloquear_proceso(pcb);

    t_solicitud_sleep *info = malloc(sizeof(t_solicitud_sleep));
    info->pcb = pcb;
    info->tiempo_sleep = tiempo_sleep;

    pthread_t hilo;
    if (pthread_create(&hilo, NULL, hilo_sleep, info) != 0)
    {
        log_error(logger, "No se pudo crear el hilo de SLEEP para el proceso %d", pcb->PID);
        free(info);
        return;
    }
    pthread_detach(hilo);
}

// Stub temporal para memoria/INIT_PROC: no implementa la operación real
// (todavía no hay conexión expuesta a Kernel Memory), reencola en LISTO
// para no perder el proceso.
static void manejar_pendiente(t_PCB *pcb, const char *nombre_syscall)
{
    log_warning(logger, "## (%d) Syscall %s todavía no implementada en el Scheduler; se reencola en LISTO",
                pcb->PID, nombre_syscall);
    cambiar_estado(pcb, LISTO);
}

void atender_syscall(t_cpu_context *cpu, t_PCB *pcb, t_solicitud_syscall *solicitud)
{
    log_info(logger, "## (%d) - Solicitó syscall: %s", pcb->PID, solicitud->nombre);

    t_instruccion tipo = string_a_instruccion(solicitud->nombre);

    switch (tipo)
    {
    case INST_EXIT:
        manejar_exit(pcb);
        liberar_cpu(cpu);
        break;

    case INST_MUTEX_CREATE:
        manejar_mutex_create(pcb, solicitud);
        redespachar_mismo_cpu(cpu, pcb);
        break;

    case INST_MUTEX_LOCK:
        if (manejar_mutex_lock(pcb, solicitud))
        {
            redespachar_mismo_cpu(cpu, pcb);
        }
        else
        {
            cambiar_estado(pcb, BLOQUEADO);
            liberar_cpu(cpu);
        }
        break;

    case INST_MUTEX_UNLOCK:
        manejar_mutex_unlock(pcb, solicitud);
        redespachar_mismo_cpu(cpu, pcb);
        break;

    case INST_SLEEP:
        manejar_sleep(pcb, solicitud);
        liberar_cpu(cpu);
        break;

    case INST_STDIN:
    case INST_STDOUT:
        manejar_io_pendiente(pcb, solicitud->nombre);
        liberar_cpu(cpu);
        break;

    case INST_MEM_ALLOC:
    case INST_MEM_FREE:
    case INST_INIT_PROC:
        manejar_pendiente(pcb, solicitud->nombre);
        liberar_cpu(cpu);
        break;

    default:
        log_error(logger, "## (%d) Syscall desconocida recibida: %s", pcb->PID, solicitud->nombre);
        cambiar_estado(pcb, LISTO);
        liberar_cpu(cpu);
        break;
    }
}
