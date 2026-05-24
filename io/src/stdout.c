#include "stdout.h"
#include "main.h"

t_stdout *deserializar_paquete_stdout(t_buffer *buffer);
void enviar_fin_io(int socket, uint32_t pid);

void atender_stdout(int fd_conexion, t_paquete *paquete)
{

    t_stdout *paquete_stdout = deserializar_paquete_stdout(paquete->buffer);

    log_info(logger, "## PID: %d Inicio de IO", paquete_stdout->pid);

    log_info(logger, "## PID: %d %s", paquete_stdout->pid, paquete_stdout->texto);
    printf("%s\n", paquete_stdout->texto);

    log_info(logger, "## PID: %d Fin de IO", paquete_stdout->pid);

    enviar_fin_io(fd_conexion, paquete_stdout->pid);

    free(paquete_stdout->texto);
    free(paquete_stdout);

    // eliminar_paquete(paquete); //este free ya lo hace el dispatch REVISAR

    
}

t_stdout *deserializar_paquete_stdout(t_buffer *buffer)
{
    t_stdout *stdout = malloc(sizeof(t_stdout));

    void *stream_ptr = buffer->stream;

    memcpy(&stdout->pid, stream_ptr, sizeof(uint32_t));
    stream_ptr += sizeof(uint32_t);
    memcpy(&stdout->largo_texto, stream_ptr, sizeof(uint32_t));
    stream_ptr += sizeof(uint32_t);
    stdout->texto = malloc(stdout->largo_texto + 1);
    memcpy(stdout->texto, stream_ptr, stdout->largo_texto);
    stdout->texto[stdout->largo_texto] = '\0';

    return stdout;
}

void enviar_fin_io(int socket, uint32_t pid)
{
    void *stream = malloc(sizeof(uint32_t));
    memcpy(stream, &pid, sizeof(uint32_t));

    t_buffer *buffer = malloc(sizeof(t_buffer));
    buffer->size = sizeof(uint32_t);
    buffer->stream = stream;

    t_paquete *paquete = malloc(sizeof(t_paquete));
    paquete->codigo_operacion = OP_STDOUT_END;
    paquete->buffer = buffer;

    enviar_paquete(socket, paquete);

    eliminar_paquete(paquete);
}
