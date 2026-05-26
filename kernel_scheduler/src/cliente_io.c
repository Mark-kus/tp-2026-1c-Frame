#include "cliente_io.h"

/*TODO: Hacer que el cliente IO reciba un paquete y en base al codigo de operacion validado en soliciar_io,
        ejecute la función correspondiente (atender_stdin, atender_stdout, atender_sleep)
        Debe ser algo así el paquere a recibit:    
        
            t_paquete io_paquete = malloc(sizeof(t_paquete));
            io_paquete->codigo_operacion = OP_STDIN_REQUEST;
            io_paquete->buffer = malloc(sizeof(t_buffer));
            io_paquete->buffer->size = sizeof(socket_ptr) +sizeof(int) * 2; // PID + cantidad de caracteres a leer y el socket de conexion
            io_paquete->buffer->stream = malloc(io_paquete->buffer->size);
            int cantidad_a_leer = 10; // Ejemplo: leer 10 caracteres
            int offset = 0;
            memcpy(io_paquete->buffer->stream + offset, &socket_ptr, sizeof(int));
            offset += sizeof(int);
            memcpy(io_paquete->buffer->stream + offset, &cantidad_a_leer, sizeof(int));

*/

static void solicitar_stdin(int fd_conexion, int pid, int cantidad_a_leer){

    t_peticion_stdin peticion;
    peticion.pid = pid;
    peticion.cantidad_a_leer = cantidad_a_leer;

    t_paquete paquete_peticion_stdin;
    paquete_peticion_stdin.codigo_operacion = OP_STDIN_REQUEST;
    paquete_peticion_stdin.buffer = malloc(sizeof(t_buffer));
    paquete_peticion_stdin.buffer->size = sizeof(t_peticion_stdin);
    paquete_peticion_stdin.buffer->stream = malloc(paquete_peticion_stdin.buffer->size);
    memcpy(paquete_peticion_stdin.buffer->stream, &peticion, sizeof(t_peticion_stdin));


    int bytes = enviar_paquete(fd_conexion, &paquete_peticion_stdin);

    /* Liberar buffers temporales del paquete de solicitud (no son liberados por enviar_paquete) */
    free(paquete_peticion_stdin.buffer->stream);
    free(paquete_peticion_stdin.buffer);

    if (bytes <= 0){
        log_error(logger, "Error al enviar");
        close(fd_conexion);
        return;
    }

     // ahora esperar respuesta del IO
    // recv(...)

    t_paquete* paquete_respuesta = recibir_paquete_socket(fd_conexion);

    if (paquete_respuesta == NULL){
        log_error(logger, "Error al recibir respuesta del IO");
        close(fd_conexion);
        return;
    }

    if (paquete_respuesta->buffer == NULL || paquete_respuesta->buffer->stream == NULL || paquete_respuesta->buffer->size < (sizeof(int) * 2)){
        log_error(logger, "Respuesta IO invalida o truncada");
        eliminar_paquete(paquete_respuesta);
        close(fd_conexion);
        return;
    }

    int offset = 0;

    int pid;
    int cantidad;

    memcpy(&pid,(char*)paquete_respuesta->buffer->stream + offset, sizeof(int));
    offset += sizeof(int);

    memcpy(&cantidad,(char*)paquete_respuesta->buffer->stream + offset,sizeof(int));
    offset += sizeof(int);

    if (cantidad < 0 || paquete_respuesta->buffer->size < (sizeof(int) * 2 + (size_t)cantidad)){
        log_error(logger, "Cantidad de mensaje invalida en respuesta IO");
        eliminar_paquete(paquete_respuesta);
        close(fd_conexion);
        return;
    }

    char* mensaje = malloc((size_t)cantidad + 1);
    if (mensaje == NULL){
        log_error(logger, "Error al allocar memoria para mensaje");
        eliminar_paquete(paquete_respuesta);
        close(fd_conexion);
        return;
    }

    memcpy(mensaje,(char*)paquete_respuesta->buffer->stream + offset, cantidad);
    mensaje[cantidad] = '\0';

    log_info(logger, "## PID: %d - Mensaje recibido: %s", pid, mensaje);
    
    free(mensaje);
    eliminar_paquete(paquete_respuesta);
}

void *solicitar_io(void *fd_conexion_ptr){
    int fd_conexion = *((int *)fd_conexion_ptr);

    log_info(logger, "## Cliente conectado al scheduler");

    if (procesar_handshake_servidor(fd_conexion) == -1){
        close(fd_conexion);
        free(fd_conexion_ptr);
        return NULL;
    }

    t_paquete *solicitud = recibir_paquete_socket(fd_conexion);
    if (solicitud == NULL){
        log_error(logger, "Error al recibir la solicitud de IO");
        close(fd_conexion);
        free(fd_conexion_ptr);
        return NULL;
    }

    if (solicitud->codigo_operacion != OP_STDIN_REQUEST || solicitud->buffer == NULL || solicitud->buffer->stream == NULL || solicitud->buffer->size < sizeof(t_peticion_stdin)){
        log_error(logger, "Operacion de IO invalida");
        eliminar_paquete(solicitud);
        close(fd_conexion);
        free(fd_conexion_ptr);
        return NULL;
    }

    t_peticion_stdin peticion;
    memcpy(&peticion, solicitud->buffer->stream, sizeof(t_peticion_stdin));
    eliminar_paquete(solicitud);

    log_info(logger, "## PID: %d Inicio de IO\n", peticion.pid);

    solicitar_stdin(fd_conexion, peticion.pid, peticion.cantidad_a_leer);

    log_info(logger, "## PID: %d Fin de IO\n", peticion.pid);

    
    free(fd_conexion_ptr);
    return NULL;
}