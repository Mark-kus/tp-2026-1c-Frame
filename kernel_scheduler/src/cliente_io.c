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

void *solicitar_stdin(void *fd_conexion_ptr){
    int fd_conexion = *((int *)fd_conexion_ptr);

    t_peticion_stdin peticion;
    peticion.pid = 1;
    peticion.cantidad_a_leer = 10;

    t_paquete paquete_peticion_stdin;
    paquete_peticion_stdin.codigo_operacion = OP_STDIN_REQUEST;
    paquete_peticion_stdin.buffer = malloc(sizeof(t_buffer));
    paquete_peticion_stdin.buffer->size = sizeof(t_peticion_stdin);
    paquete_peticion_stdin.buffer->stream = malloc(paquete_peticion_stdin.buffer->size);
    memcpy(paquete_peticion_stdin.buffer->stream, &peticion, sizeof(t_peticion_stdin));


    int bytes = enviar_paquete(fd_conexion, &paquete_peticion_stdin);

    if (bytes <= 0){
        log_error(logger, "Error al enviar");
        close(fd_conexion);
        return NULL;
    }

     // ahora esperar respuesta del IO
    // recv(...)

    t_paquete* paquete_respuesta = recibir_paquete_socket(fd_conexion);

    if (paquete_respuesta == NULL){
        log_error(logger, "Error al recibir respuesta del IO");

        close(fd_conexion);

        return NULL;
    }

    if (bytes <= 0){
        log_error(logger, "Error al recibir respuesta del IO");
        eliminar_paquete(paquete_respuesta);
        close(fd_conexion);
        return NULL;
    }

    int offset = 0;

    int pid;
    int cantidad;

    memcpy(&pid,(char*)paquete_respuesta->buffer->stream + offset, sizeof(int));
    offset += sizeof(int);

    memcpy(&cantidad,(char*)paquete_respuesta->buffer->stream + offset,sizeof(int));
    offset += sizeof(int);

    char* mensaje = malloc(cantidad + 1);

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
        return NULL;
    }

    int pid = 0; // TODO: obtener el PID del paquete

    log_info(logger, "## PID: %d Inicio de IO\n", pid);

    // TODO: aca deberia haber un switch que lea los codigos de operacion y ejecute la funcion correspondiente (atender_stdin, atender_stdout, atender_sleep)
    solicitar_stdin(fd_conexion_ptr);

    log_info(logger, "## PID: %d Fin de IO\n", pid);

    
    free(fd_conexion_ptr);
    return NULL;
}