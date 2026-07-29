#include "km_cliente.h"
#include "corto_plazo.h"
#include "pausa.h"
#include "mediano_plazo.h"

static int fd_km = -1;
static pthread_mutex_t mutex_km_req = PTHREAD_MUTEX_INITIALIZER;

// Se postea una sola vez, cuando la conexion con KM quedo lista.
static pthread_mutex_t mutex_listo = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cond_listo = PTHREAD_COND_INITIALIZER;
static bool km_listo = false;

void destruir_respuesta_km(t_respuesta_km *respuesta)
{
    if (respuesta == NULL)
        return;

    free(respuesta->stream);
    free(respuesta);
}

void km_cliente_init(int fd)
{
    pthread_mutex_lock(&mutex_listo);
    fd_km = fd;
    km_listo = true;
    pthread_cond_broadcast(&cond_listo);
    pthread_mutex_unlock(&mutex_listo);

    // Log obligatorio del Kernel Scheduler. Va acá y no en el punto donde se abre el
    // socket porque recién con el handshake hecho y el cliente inicializado la conexión
    // está realmente establecida, que es lo que el log afirma.
    log_info(logger, "## Conectado a Kernel Memory");
}

void km_cliente_esperar_listo(void)
{
    pthread_mutex_lock(&mutex_listo);
    while (!km_listo)
        pthread_cond_wait(&cond_listo, &mutex_listo);
    pthread_mutex_unlock(&mutex_listo);
}

// Kernel Memory necesita compactar y no puede hacerlo con procesos ejecutando. Se
// desalojan TODAS las CPUs, se espera a que confirmen y recien ahi se autoriza.
//
// Se llama desde km_solicitar() con mutex_km_req tomado, asi que tiene prohibido volver
// a llamar a km_solicitar() (el mutex no es recursivo). No lo necesita: solo toca CPUs.
static void atender_compactacion(void)
{
    log_info(logger, "## Inicio de compactación");

    // Antes de tocar las CPUs: que el planificador no despache nada nuevo. El chequeo
    // de pausa vive adentro de la seccion critica de listado_cpus, asi que a partir de
    // acá ninguna CPU puede recibir un proceso.
    pausar_planificacion();

    int a_desalojar = interrumpir_todas_las_cpus();
    fijar_desalojos_pendientes(a_desalojar);

    // Las CPUs que estan en CPU_EN_SYSCALL quedan afuera a proposito: no estan tocando
    // memoria de sticks, y ademas su hilo de escucha necesitaria mutex_km_req (que
    // tenemos nosotros) para poder avanzar, con lo cual esperarlas seria un deadlock.
    esperar_desalojos();

    uint32_t *ok = calloc(1, sizeof(uint32_t));
    enviar_y_eliminar_paquete(fd_km, OP_OK, ok, sizeof(uint32_t));
}

// Convierte un t_paquete recibido en la respuesta que devolvemos al llamador,
// quedandose con el stream para no copiarlo.
static t_respuesta_km *armar_respuesta(t_paquete *paquete)
{
    t_respuesta_km *respuesta = malloc(sizeof(t_respuesta_km));
    if (respuesta == NULL)
        return NULL;

    respuesta->codigo = paquete->codigo_operacion;
    respuesta->size = paquete->buffer->size;
    respuesta->stream = paquete->buffer->stream;

    // Le sacamos el stream al paquete para que eliminar_paquete() no lo libere.
    paquete->buffer->stream = NULL;
    paquete->buffer->size = 0;

    return respuesta;
}

t_respuesta_km *km_solicitar(op_code codigo, void *stream, uint32_t size)
{
    if (fd_km < 0)
    {
        log_error(logger, "Pedido a Kernel Memory sin conexion establecida (opcode %d)", codigo);
        free(stream);
        return NULL;
    }

    pthread_mutex_lock(&mutex_km_req);

    if (enviar_y_eliminar_paquete(fd_km, codigo, stream, size) == -1)
    {
        log_error(logger, "No se pudo enviar el pedido %d a Kernel Memory", codigo);
        pthread_mutex_unlock(&mutex_km_req);
        return NULL;
    }

    t_respuesta_km *respuesta = NULL;
    bool hubo_compactacion = false;

    while (1)
    {
        t_paquete *paquete = recibir_paquete_socket(fd_km);
        if (paquete == NULL)
        {
            log_error(logger, "Se corto la conexion con Kernel Memory esperando respuesta a %d", codigo);
            break;
        }

        // KM puede intercalar este aviso en el medio de OP_CREAR_SEGMENTO: no es la
        // respuesta al pedido, es una condicion que hay que resolver antes de que
        // KM pueda seguir. Se atiende y se sigue esperando la respuesta real.
        if (paquete->codigo_operacion == OP_INFORMAR_COMPACTACION)
        {
            eliminar_paquete(paquete);
            atender_compactacion();
            hubo_compactacion = true;
            continue;
        }

        // Red de seguridad: estos avisos ahora van por la conexion de eventos, asi que
        // por aca no deberian llegar. Si llegan, se ignoran en vez de tomarlos como la
        // respuesta al pedido en curso, que era el bug original.
        if (paquete->codigo_operacion == OP_INFORMAR_TAMANIO ||
            paquete->codigo_operacion == OP_INFORMAR_CORRUPCION)
        {
            log_warning(logger, "Llegó un aviso (opcode %d) por la conexión de pedidos; se ignora",
                        paquete->codigo_operacion);
            eliminar_paquete(paquete);
            continue;
        }

        respuesta = armar_respuesta(paquete);
        eliminar_paquete(paquete);
        break;
    }

    pthread_mutex_unlock(&mutex_km_req);

    // Recien ahora, con la respuesta final del pedido en la mano y el mutex liberado,
    // se puede reanudar: la compactacion ya termino del lado de Kernel Memory.
    // intentar_desuspender_procesos() necesita mutex_km_req, por eso va despues del
    // unlock y no adentro de atender_compactacion().
    if (hubo_compactacion)
    {
        reanudar_planificacion();
        log_info(logger, "## Fin de compactación");
        intentar_desuspender_procesos();
    }

    return respuesta;
}

// Todos los pedidos simples responden OP_OK / OP_ERROR; esto centraliza el chequeo.
static bool respuesta_fue_ok(t_respuesta_km *respuesta)
{
    bool ok = respuesta != NULL && respuesta->codigo == OP_OK;
    destruir_respuesta_km(respuesta);
    return ok;
}

bool km_crear_proceso(uint32_t pid, uint32_t prioridad, const char *path)
{
    if (path == NULL)
    {
        log_error(logger, "No se puede crear el proceso %u sin path de pseudocodigo", pid);
        return false;
    }

    uint32_t largo_path = strlen(path);
    uint32_t size = sizeof(uint32_t) * 3 + largo_path;

    void *stream = malloc(size);
    if (stream == NULL)
        return false;

    char *cursor = stream;
    memcpy(cursor, &pid, sizeof(uint32_t));
    cursor += sizeof(uint32_t);
    memcpy(cursor, &prioridad, sizeof(uint32_t));
    cursor += sizeof(uint32_t);
    memcpy(cursor, &largo_path, sizeof(uint32_t));
    cursor += sizeof(uint32_t);
    memcpy(cursor, path, largo_path);

    return respuesta_fue_ok(km_solicitar(OP_CREAR_PROCESO, stream, size));
}

// Arma el payload [PID] que comparten varios pedidos.
static void *stream_de_pid(uint32_t pid)
{
    void *stream = malloc(sizeof(uint32_t));
    if (stream != NULL)
        memcpy(stream, &pid, sizeof(uint32_t));
    return stream;
}

bool km_finalizar_proceso(uint32_t pid)
{
    void *stream = stream_de_pid(pid);
    if (stream == NULL)
        return false;

    return respuesta_fue_ok(km_solicitar(OP_FINALIZAR_PROCESO, stream, sizeof(uint32_t)));
}

bool km_suspender_proceso(uint32_t pid)
{
    void *stream = stream_de_pid(pid);
    if (stream == NULL)
        return false;

    return respuesta_fue_ok(km_solicitar(OP_SUSPENDER_PROCESO, stream, sizeof(uint32_t)));
}

bool km_desuspender_proceso(uint32_t pid)
{
    void *stream = stream_de_pid(pid);
    if (stream == NULL)
        return false;

    return respuesta_fue_ok(km_solicitar(OP_DESUSPENDER_PROCESO, stream, sizeof(uint32_t)));
}

bool km_proceso_entra_sin_compactar(uint32_t pid)
{
    void *stream = stream_de_pid(pid);
    if (stream == NULL)
        return false;

    t_respuesta_km *respuesta = km_solicitar(OP_CONSULTAR_ESPACIO, stream, sizeof(uint32_t));

    bool entra = false;
    if (respuesta != NULL && respuesta->codigo == OP_OK && respuesta->size >= sizeof(uint32_t))
    {
        uint32_t entra_serializado;
        memcpy(&entra_serializado, respuesta->stream, sizeof(uint32_t));
        entra = entra_serializado != 0;
    }

    destruir_respuesta_km(respuesta);
    return entra;
}

bool km_crear_segmento(uint32_t pid, uint32_t sid, uint32_t tamanio)
{
    uint32_t size = sizeof(uint32_t) * 3;
    void *stream = malloc(size);
    if (stream == NULL)
        return false;

    char *cursor = stream;
    memcpy(cursor, &pid, sizeof(uint32_t));
    cursor += sizeof(uint32_t);
    memcpy(cursor, &sid, sizeof(uint32_t));
    cursor += sizeof(uint32_t);
    memcpy(cursor, &tamanio, sizeof(uint32_t));

    return respuesta_fue_ok(km_solicitar(OP_CREAR_SEGMENTO, stream, size));
}

bool km_eliminar_segmento(uint32_t pid, uint32_t sid)
{
    uint32_t size = sizeof(uint32_t) * 2;
    void *stream = malloc(size);
    if (stream == NULL)
        return false;

    char *cursor = stream;
    memcpy(cursor, &pid, sizeof(uint32_t));
    cursor += sizeof(uint32_t);
    memcpy(cursor, &sid, sizeof(uint32_t));

    return respuesta_fue_ok(km_solicitar(OP_ELIMINAR_SEGMENTO, stream, size));
}

void *km_leer_memoria(uint32_t pid, uint32_t dir_logica, uint32_t tamanio)
{
    uint32_t size = sizeof(uint32_t) * 3;
    void *stream = malloc(size);
    if (stream == NULL)
        return NULL;

    char *cursor = stream;
    memcpy(cursor, &pid, sizeof(uint32_t));
    cursor += sizeof(uint32_t);
    memcpy(cursor, &dir_logica, sizeof(uint32_t));
    cursor += sizeof(uint32_t);
    memcpy(cursor, &tamanio, sizeof(uint32_t));

    t_respuesta_km *respuesta = km_solicitar(OP_MEMORY_READ, stream, size);
    if (respuesta == NULL || respuesta->codigo != OP_OK || respuesta->size < tamanio)
    {
        destruir_respuesta_km(respuesta);
        return NULL;
    }

    void *datos = malloc(tamanio);
    if (datos != NULL)
        memcpy(datos, respuesta->stream, tamanio);

    destruir_respuesta_km(respuesta);
    return datos;
}

bool km_escribir_memoria(uint32_t pid, uint32_t dir_logica, uint32_t tamanio, void *datos)
{
    uint32_t size = sizeof(uint32_t) * 3 + tamanio;
    void *stream = malloc(size);
    if (stream == NULL)
        return false;

    char *cursor = stream;
    memcpy(cursor, &pid, sizeof(uint32_t));
    cursor += sizeof(uint32_t);
    memcpy(cursor, &dir_logica, sizeof(uint32_t));
    cursor += sizeof(uint32_t);
    memcpy(cursor, &tamanio, sizeof(uint32_t));
    cursor += sizeof(uint32_t);
    memcpy(cursor, datos, tamanio);

    return respuesta_fue_ok(km_solicitar(OP_MEMORY_WRITE, stream, size));
}
