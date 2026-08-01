#include "syscalls.h"
#include "mutex.h"
#include "mediano_plazo.h"
#include "cliente_io.h"
#include "largo_plazo.h"
#include "km_cliente.h"
#include "pausa.h"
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

static int leer_uint32(char **cursor, uint32_t *restante, uint32_t *valor)
{
    if (*restante < sizeof(uint32_t))
        return -1;

    memcpy(valor, *cursor, sizeof(uint32_t));
    *cursor += sizeof(uint32_t);
    *restante -= sizeof(uint32_t);
    return 0;
}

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

static void redespachar_mismo_cpu(t_cpu_context *cpu, t_PCB *pcb)
{

    if (esta_pausado())
    {
        cambiar_estado_al_frente(pcb, LISTO);
        liberar_cpu(cpu);
        return;
    }

    if (debe_ceder_por_prioridad(pcb))
    {
        log_info(logger, "## (%d) Cede la CPU: hay un proceso más prioritario en READY", pcb->PID);
        cambiar_estado(pcb, LISTO);
        liberar_cpu(cpu);
        return;
    }

    pthread_mutex_lock(&cpu->mutex);
    cpu->estado = CPU_EJECUTANDO;
    int fd_dispatch = cpu->fd_dispatch;
    pthread_mutex_unlock(&cpu->mutex);

    enviar_proceso_a_ejecutar(fd_dispatch, pcb);
}

static void manejar_exit(t_PCB *pcb)
{
    finalizar_proceso(pcb, "EXIT");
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

        desbloquear_proceso(desbloqueado);
    }
}

typedef struct
{
    t_PCB *pcb;
    uint32_t dir_logica;
    uint32_t tamanio;
} t_solicitud_io_memoria;

static void finalizar_io(t_PCB *pcb)
{
    if (pcb == NULL)
        return;

    const char *destino = (pcb->estado == SUSPENDIDO_BLOQUEADO) ? "SUSP. READY" : "READY";
    log_info(logger, "## (%d) finalizó IO y pasa a %s", pcb->PID, destino);

    desbloquear_proceso(pcb);
}

static void *hilo_stdout(void *arg)
{
    t_solicitud_io_memoria *info = arg;

    if (!traer_a_memoria_para_io(info->pcb))
    {
        log_error(logger, "## (%d) STDOUT: el proceso no pudo volver a memoria", info->pcb->PID);
        desbloquear_proceso(info->pcb);
        free(info);
        return NULL;
    }

    void *contenido = km_leer_memoria(info->pcb->PID, info->dir_logica, info->tamanio);
    if (contenido == NULL)
    {
        log_error(logger, "## (%d) STDOUT: no se pudo leer memoria (dir_logica=%u, tamanio=%u)",
                  info->pcb->PID, info->dir_logica, info->tamanio);
        desbloquear_proceso(info->pcb);
        free(info);
        return NULL;
    }

    t_io_context *io = buscar_io_libre(ROLE_IO_STDOUT);
    if (io == NULL)
    {
        log_error(logger, "## (%d) No hay módulo IO de tipo STDOUT conectado/libre", info->pcb->PID);
        free(contenido);
        desbloquear_proceso(info->pcb);
        free(info);
        return NULL;
    }

    solicitar_stdout(io, info->pcb->PID, contenido, info->tamanio);
    liberar_io(io);
    free(contenido);

    finalizar_io(info->pcb);

    free(info);
    return NULL;
}

static void manejar_stdout(t_PCB *pcb, t_solicitud_syscall *solicitud)
{
    if (solicitud->cantidad_argumentos < 2)
    {
        log_error(logger, "## (%d) STDOUT necesita dirección lógica y tamaño", pcb->PID);
        cambiar_estado(pcb, LISTO);
        return;
    }

    uint32_t dir_logica = (uint32_t)strtoul(solicitud->argumentos[0], NULL, 10);
    uint32_t tamanio = (uint32_t)strtoul(solicitud->argumentos[1], NULL, 10);

    bloquear_proceso(pcb);

    t_solicitud_io_memoria *info = malloc(sizeof(t_solicitud_io_memoria));
    info->pcb = pcb;
    info->dir_logica = dir_logica;
    info->tamanio = tamanio;

    pthread_t hilo;
    if (pthread_create(&hilo, NULL, hilo_stdout, info) != 0)
    {
        log_error(logger, "No se pudo crear el hilo de STDOUT para el proceso %d", pcb->PID);
        free(info);
        return;
    }
    pthread_detach(hilo);
}

static void *hilo_stdin(void *arg)
{
    t_solicitud_io_memoria *info = arg;

    t_io_context *io = buscar_io_libre(ROLE_IO_STDIN);
    if (io == NULL)
    {
        log_error(logger, "## (%d) No hay módulo IO de tipo STDIN conectado/libre", info->pcb->PID);
        desbloquear_proceso(info->pcb);
        free(info);
        return NULL;
    }

    char *contenido = solicitar_stdin(io, info->pcb->PID, info->tamanio);
    liberar_io(io);

    if (contenido == NULL)
    {
        log_error(logger, "## (%d) STDIN: no se pudo leer del módulo IO", info->pcb->PID);
        desbloquear_proceso(info->pcb);
        free(info);
        return NULL;
    }

    if (!traer_a_memoria_para_io(info->pcb))
    {
        log_error(logger, "## (%d) STDIN: se descarta el resultado, el proceso no pudo volver a memoria",
                  info->pcb->PID);
    }
    else if (!km_escribir_memoria(info->pcb->PID, info->dir_logica, info->tamanio, contenido))
    {
        log_error(logger, "## (%d) STDIN: no se pudo escribir el resultado en memoria (dir_logica=%u, tamanio=%u)",
                  info->pcb->PID, info->dir_logica, info->tamanio);
    }

    free(contenido);
    finalizar_io(info->pcb);

    free(info);
    return NULL;
}

static void manejar_stdin(t_PCB *pcb, t_solicitud_syscall *solicitud)
{
    if (solicitud->cantidad_argumentos < 2)
    {
        log_error(logger, "## (%d) STDIN necesita dirección lógica y tamaño", pcb->PID);
        cambiar_estado(pcb, LISTO);
        return;
    }

    uint32_t dir_logica = (uint32_t)strtoul(solicitud->argumentos[0], NULL, 10);
    uint32_t tamanio = (uint32_t)strtoul(solicitud->argumentos[1], NULL, 10);

    bloquear_proceso(pcb);

    t_solicitud_io_memoria *info = malloc(sizeof(t_solicitud_io_memoria));
    info->pcb = pcb;
    info->dir_logica = dir_logica;
    info->tamanio = tamanio;

    pthread_t hilo;
    if (pthread_create(&hilo, NULL, hilo_stdin, info) != 0)
    {
        log_error(logger, "No se pudo crear el hilo de STDIN para el proceso %d", pcb->PID);
        free(info);
        return;
    }
    pthread_detach(hilo);
}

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
        desbloquear_proceso(info->pcb);
        free(info);
        return NULL;
    }

    solicitar_sleep(io, info->pcb->PID, info->tiempo_sleep);
    liberar_io(io);

    finalizar_io(info->pcb);

    free(info);
    return NULL;
}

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

static void manejar_init_proc(t_PCB *padre, t_solicitud_syscall *solicitud)
{
    if (solicitud->cantidad_argumentos < 2)
    {
        log_error(logger, "## (%d) INIT_PROC necesita path y prioridad", padre->PID);
        return;
    }

    char *path = solicitud->argumentos[0];
    uint32_t prioridad = (uint32_t)string_a_entero(solicitud->argumentos[1]);
    uint32_t pid_hijo = siguiente_pid();

    t_PCB *hijo = crear_proceso(pid_hijo, prioridad, path);
    if (hijo == NULL)
    {
        log_error(logger, "## (%d) No se pudo crear el proceso hijo con path %s", padre->PID, path);
        return;
    }

    admitir_proceso(hijo);
}

static void manejar_mem_alloc(t_PCB *pcb, t_solicitud_syscall *solicitud)
{

    if (solicitud->cantidad_argumentos < 2)
    {
        log_error(logger, "## (%d) MEM_ALLOC necesita id de segmento y tamaño", pcb->PID);
        return;
    }

    uint32_t sid = (uint32_t)string_a_entero(solicitud->argumentos[0]);
    uint32_t tamanio = (uint32_t)string_a_entero(solicitud->argumentos[1]);

    if (!km_crear_segmento(pcb->PID, sid, tamanio))
    {

        log_error(logger, "## (%d) MEM_ALLOC de %u bytes rechazado por Kernel Memory", pcb->PID, tamanio);
        finalizar_proceso(pcb, "OUT_OF_MEMORY");
        return;
    }

    log_info(logger, "## (%d) MEM_ALLOC - Segmento: %u - Tamaño: %u", pcb->PID, sid, tamanio);
}

static void manejar_mem_free(t_PCB *pcb, t_solicitud_syscall *solicitud)
{
    if (solicitud->cantidad_argumentos < 1)
    {
        log_error(logger, "## (%d) MEM_FREE sin id de segmento", pcb->PID);
        return;
    }

    uint32_t sid = (uint32_t)string_a_entero(solicitud->argumentos[0]);

    if (!km_eliminar_segmento(pcb->PID, sid))
    {
        log_error(logger, "## (%d) MEM_FREE del segmento %u falló", pcb->PID, sid);
        return;
    }

    log_info(logger, "## (%d) MEM_FREE - Segmento: %u", pcb->PID, sid);

    intentar_desuspender_procesos();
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

            bloquear_proceso(pcb);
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
        manejar_stdin(pcb, solicitud);
        liberar_cpu(cpu);
        break;

    case INST_STDOUT:
        manejar_stdout(pcb, solicitud);
        liberar_cpu(cpu);
        break;

    case INST_INIT_PROC:
        manejar_init_proc(pcb, solicitud);
        redespachar_mismo_cpu(cpu, pcb);
        break;

    case INST_MEM_ALLOC:
        manejar_mem_alloc(pcb, solicitud);

        if (pcb->estado == TERMINADO)
            liberar_cpu(cpu);
        else
            redespachar_mismo_cpu(cpu, pcb);
        break;

    case INST_MEM_FREE:
        manejar_mem_free(pcb, solicitud);
        redespachar_mismo_cpu(cpu, pcb);
        break;

    default:
        log_error(logger, "## (%d) Syscall desconocida recibida: %s", pcb->PID, solicitud->nombre);
        cambiar_estado(pcb, LISTO);
        liberar_cpu(cpu);
        break;
    }
}
