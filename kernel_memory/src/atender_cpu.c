#include "atender_cpu.h"

static int enviar_instruccion_memoria(int fd_conexion, uint32_t pid, uint32_t pc, char *instruccion)
{
    char *instruccion_a_enviar = NULL;

    char *instruccion_origen = (instruccion != NULL) ? instruccion : "";

    instruccion_a_enviar = string_duplicate(instruccion_origen);
    if (instruccion_a_enviar == NULL)
    {
        return -1;
    }

    uint32_t size = (uint32_t)(strlen(instruccion_a_enviar) + 1);

    // Retardo configurable que simula el costo de acceder a la memoria de instrucciones.
    // Va acá, antes de contestar, que es lo que pide el enunciado ("tiempo que se debe
    // esperar antes de contestar una petición de instrucción").
    if (INSTRUCTION_DELAY > 0)
        usleep((useconds_t)INSTRUCTION_DELAY * 1000);

    log_info(logger,
             "## PID: %u - Obtener instrucción: %u - Instrucción: %s",
             pid,
             pc,
             instruccion_a_enviar);

    return enviar_y_eliminar_paquete(fd_conexion,
                                     OP_OK,
                                     instruccion_a_enviar,
                                     size);
}

static int procesar_fetch_instruccion(int fd_conexion, t_paquete *paquete)
{
    if (paquete->buffer == NULL ||
        paquete->buffer->stream == NULL ||
        paquete->buffer->size < sizeof(uint32_t) * 2)
    {
        log_error(logger, "Paquete de fetch inválido");
        return -1;
    }

    uint32_t pid;
    uint32_t pc;

    memcpy(&pid, paquete->buffer->stream, sizeof(uint32_t));
    memcpy(&pc,
           (char *)paquete->buffer->stream + sizeof(uint32_t),
           sizeof(uint32_t));

    char *instruccion = gestor_instrucciones_obtener(pid, pc);

    if (instruccion == NULL)
    {
        log_error(logger,
                  "No se encontró la instrucción para PID %u y PC %u",
                  pid,
                  pc);
    }

    return enviar_instruccion_memoria(fd_conexion,
                                      pid,
                                      pc,
                                      instruccion);
}

void *atender_cpu(void *fd_conexion_ptr)
{
    int fd_conexion = *((int *)fd_conexion_ptr);
    free(fd_conexion_ptr);

    while (1)
    {
        t_paquete *paquete = recibir_paquete_socket(fd_conexion);

        if (paquete == NULL)
            break;

        switch (paquete->codigo_operacion)
        {
        case OP_IDENTIFICAR_CPU:
        {
            // La CPU manda [largo][id] apenas termina el handshake. Es lo único que nos
            // permite loguear QUÉ CPU se conectó: el handshake sólo trae el rol.
            uint32_t largo = 0;

            if (paquete->buffer->size < sizeof(uint32_t))
            {
                log_error(logger, "OP_IDENTIFICAR_CPU truncado");
                break;
            }

            memcpy(&largo, paquete->buffer->stream, sizeof(uint32_t));

            if (paquete->buffer->size < sizeof(uint32_t) + largo)
            {
                log_error(logger, "OP_IDENTIFICAR_CPU con id truncado");
                break;
            }

            char *id_cpu = malloc(largo + 1);
            memcpy(id_cpu, (char *)paquete->buffer->stream + sizeof(uint32_t), largo);
            id_cpu[largo] = '\0';

            log_info(logger, "## CPU %s Conectada", id_cpu);
            free(id_cpu);
            break;
        }

        case OP_PSEUDOCODE_READ:

            if (procesar_fetch_instruccion(fd_conexion, paquete) <= 0)
            {
                log_error(logger, "No se pudo responder al fetch");
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            break;

        case OP_SOLICITAR_CONTEXTO:
        {
            if (paquete->buffer == NULL || paquete->buffer->stream == NULL ||
                paquete->buffer->size < sizeof(uint32_t))
            {
                log_error(logger, "Paquete OP_SOLICITAR_CONTEXTO inválido");
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            uint32_t pid = 0;
            memcpy(&pid, paquete->buffer->stream, sizeof(uint32_t));

            t_registros registros = gestor_contexto_obtener(pid);

            // Se usa una t_list local y no un t_tabla_segmentos: ese struct describe el
            // formato de red (array plano), no la estructura de trabajo de este modulo.
            t_list *segmentos_del_pid = list_create();
            obtener_segmentos_por_pid(tabla_de_segmentos, pid, segmentos_del_pid);
            uint32_t cantidad_segmentos = (uint32_t)list_size(segmentos_del_pid);

            // Payload: [t_registros][uint32_t cantidad_segmentos][t_segmento × cantidad]
            uint32_t bytes_segmentos = cantidad_segmentos * sizeof(t_segmento);
            uint32_t tam_paquete = sizeof(t_registros) + sizeof(uint32_t) + bytes_segmentos;

            void *stream_resp = malloc(tam_paquete);
            if (stream_resp == NULL)
            {
                log_error(logger, "Error al alocar respuesta de contexto para PID %u", pid);
                list_destroy(segmentos_del_pid);
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            char *cursor = stream_resp;
            memcpy(cursor, &registros, sizeof(t_registros));
            cursor += sizeof(t_registros);
            memcpy(cursor, &cantidad_segmentos, sizeof(uint32_t));
            cursor += sizeof(uint32_t);

            // Los segmentos van uno por uno: la t_list son nodos enlazados, asi que
            // copiarla de una sola vez mandaria punteros. Cada t_segmento lleva su
            // id_segmento, que es con lo que la MMU de la CPU los busca (la posicion
            // en el array no significa nada: la tabla puede tener huecos por MEM_FREE).
            for (uint32_t i = 0; i < cantidad_segmentos; i++)
            {
                t_segmento *segmento = list_get(segmentos_del_pid, i);
                memcpy(cursor, segmento, sizeof(t_segmento));
                cursor += sizeof(t_segmento);
            }

            // La lista es solo el contenedor del recorrido; los t_segmento siguen
            // siendo de tabla_de_segmentos, asi que se destruye sin liberar elementos.
            list_destroy(segmentos_del_pid);

            if (enviar_y_eliminar_paquete(fd_conexion, OP_OK, stream_resp, tam_paquete) <= 0)
            {
                log_error(logger, "Error enviando contexto al CPU para PID %u", pid);
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            log_info(logger, "PID: %u - Contexto enviado al CPU (PC=%u, segmentos=%u)",
                     pid, registros.PC, cantidad_segmentos);
            break;
        }
        case OP_GUARDAR_CONTEXTO:
        {
            if (paquete->buffer == NULL || paquete->buffer->stream == NULL ||
                paquete->buffer->size < sizeof(uint32_t) + sizeof(t_registros))
            {
                log_error(logger, "Paquete OP_GUARDAR_CONTEXTO inválido");
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            uint32_t pid = 0;
            memcpy(&pid, paquete->buffer->stream, sizeof(uint32_t));

            t_registros registros;
            memcpy(&registros, (char *)paquete->buffer->stream + sizeof(uint32_t), sizeof(t_registros));

            gestor_contexto_guardar(pid, registros);

            int *ok = malloc(sizeof(int));
            if (ok == NULL)
            {
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }
            *ok = 0;

            if (enviar_y_eliminar_paquete(fd_conexion, OP_OK, ok, sizeof(int)) <= 0)
            {
                log_error(logger, "Error enviando OK de contexto guardado para PID %u", pid);
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }
            break;
        }
        case OP_MEMORY_LAYOUT_REQUEST:
        {
            // Respuesta: [uint32_t TAM_MAX] + payload de serializar_layout_sticks(),
            // o sea [uint32 cantidad] y por cada stick [tamanio][puerto][largo_ip][ip].
            //
            // La CPU vuelve a pedir esto cada vez que se topa con una dirección física
            // que no cae en ninguno de los sticks que conoce: así se entera de los que
            // se enchufaron después de que ella arrancara y se puede conectar sola.
            uint32_t bytes_sticks = 0;
            void *layout_sticks = serializar_layout_sticks(tabla_de_sticks, &bytes_sticks);

            if (layout_sticks == NULL)
            {
                log_error(logger, "Error al serializar el layout de sticks");
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            uint32_t tam_paquete = sizeof(uint32_t) + bytes_sticks;
            void *stream = malloc(tam_paquete);
            if (stream == NULL)
            {
                log_error(logger, "Error al alocar respuesta de layout");
                free(layout_sticks);
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            memcpy(stream, &TAM_MAX_SEGMENTO, sizeof(uint32_t));
            memcpy((char *)stream + sizeof(uint32_t), layout_sticks, bytes_sticks);

            uint32_t cantidad_sticks = 0;
            memcpy(&cantidad_sticks, layout_sticks, sizeof(uint32_t));
            free(layout_sticks);

            if (enviar_y_eliminar_paquete(fd_conexion, OP_OK, stream, tam_paquete) <= 0)
            {
                log_error(logger, "Error enviando layout al CPU");
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }

            log_info(logger, "Layout enviado al CPU (TAM_MAX=%u, sticks=%u)", TAM_MAX_SEGMENTO, cantidad_sticks);
            break;
        }
        case OP_MEMORY_READ:
        case OP_MEMORY_WRITE:
            // Stubs: se implementan cuando llegue MEM_ALLOC/MEM_FREE
            if (enviar_ok_memoria(fd_conexion) <= 0)
            {
                log_error(logger, "No se pudo responder OK al pedido de memoria");
                eliminar_paquete(paquete);
                close(fd_conexion);
                return NULL;
            }
            break;

        default:

            log_error(logger,
                      "CPU envió opcode inválido: %d",
                      paquete->codigo_operacion);

            eliminar_paquete(paquete);
            close(fd_conexion);
            return NULL;
        }

        eliminar_paquete(paquete);
    }

    close(fd_conexion);
    return NULL;
}