#include "km_cliente.h"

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
}

void km_cliente_esperar_listo(void)
{
    pthread_mutex_lock(&mutex_listo);
    while (!km_listo)
        pthread_cond_wait(&cond_listo, &mutex_listo);
    pthread_mutex_unlock(&mutex_listo);
}

// Avisos que Kernel Memory manda por iniciativa propia, no como respuesta a un pedido.
static void manejar_evento_km(t_paquete *paquete)
{
    switch (paquete->codigo_operacion)
    {
    case OP_INFORMAR_TAMANIO:
    {
        uint32_t memoria_total = 0;
        if (paquete->buffer->size >= sizeof(uint32_t))
            memcpy(&memoria_total, paquete->buffer->stream, sizeof(uint32_t));

        log_info(logger, "## Kernel Memory informó memoria total: %u bytes", memoria_total);
        // TODO (Fase 7): hay memoria nueva, intentar des-suspender procesos.
        break;
    }

    case OP_INFORMAR_CORRUPCION:
        log_error(logger, "## Kernel Memory informó corrupción de memoria");
        // TODO (Fase 6): disparar el BSOD.
        break;

    default:
        break;
    }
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
            // TODO (Fase 8): desalojar todas las CPUs y esperar confirmacion antes
            // de autorizar. Por ahora se autoriza de una para no trabar a KM.
            log_info(logger, "## Inicio de compactación");
            uint32_t *ok = calloc(1, sizeof(uint32_t));
            enviar_y_eliminar_paquete(fd_km, OP_OK, ok, sizeof(uint32_t));
            continue;
        }

        // KM manda estos avisos sin que se los pidan (se conecto un stick, se cayo un
        // stick) por este mismo socket, asi que pueden aparecer justo en el medio de
        // un pedido. Si los tomaramos como respuesta, el pedido fallaria por un
        // paquete que no tenia nada que ver.
        // TODO (Fase 6): mover estos avisos a una conexion dedicada a eventos.
        if (paquete->codigo_operacion == OP_INFORMAR_TAMANIO ||
            paquete->codigo_operacion == OP_INFORMAR_CORRUPCION)
        {
            manejar_evento_km(paquete);
            eliminar_paquete(paquete);
            continue;
        }

        respuesta = armar_respuesta(paquete);
        eliminar_paquete(paquete);
        break;
    }

    pthread_mutex_unlock(&mutex_km_req);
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
