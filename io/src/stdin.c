#include "stdin.h"

void enviar_stdin_al_scheduler(int socket, int pid, char* buffer, int cantidad) {
    t_paquete* paquete = malloc(sizeof(t_paquete));
    if (paquete == NULL) {
        log_error(logger, "Error al allocar memoria para el paquete de IO");
        return;
    }

    paquete->codigo_operacion = OP_STDIN_RESPONSE;
    paquete->buffer = malloc(sizeof(t_buffer));
    if (paquete->buffer == NULL) {
        log_error(logger, "Error al allocar memoria para el buffer de IO");
        free(paquete);
        return;
    }

    paquete->buffer->size = sizeof(int) * 2 + cantidad;
    paquete->buffer->stream = malloc(paquete->buffer->size);
    if (paquete->buffer->stream == NULL) {
        log_error(logger, "Error al allocar memoria para el stream de IO");
        free(paquete->buffer);
        free(paquete);
        return;
    }

    int offset = 0;

    // PID
    memcpy(paquete->buffer->stream + offset, &pid, sizeof(int));
    offset += sizeof(int);

    // CANTIDAD CARACTERES
    memcpy(paquete->buffer->stream + offset, &cantidad, sizeof(int));
    offset += sizeof(int);

    // BUFFER CON EL INPUT
    memcpy(paquete->buffer->stream + offset, buffer, cantidad);

    enviar_paquete(socket, paquete);
    eliminar_paquete(paquete);
}

void atender_stdin(int fd_conexion, t_paquete *solicitud_kernel_scheduler) {
    if (solicitud_kernel_scheduler == NULL || solicitud_kernel_scheduler->buffer == NULL || solicitud_kernel_scheduler->buffer->stream == NULL || solicitud_kernel_scheduler->buffer->size < sizeof(t_peticion_stdin)){
        log_error(logger, "Solicitud STDIN invalida o truncada");
        return;
    }

    t_peticion_stdin peticion;
    memcpy(&peticion, solicitud_kernel_scheduler->buffer->stream, sizeof(t_peticion_stdin));

    int pid = peticion.pid;
    int cantidad_a_leer = peticion.cantidad_a_leer;

    char *input = malloc(cantidad_a_leer + 1);   
    if (!input) {
        perror("malloc");
        log_error(logger, "Error al allocar memoria para input de IO");
        return;
    }
    
    log_info(logger, "PID: %d - Ingrese %d caracteres:", pid, cantidad_a_leer);
    //Copiar el input a un buffer del tamaño solicitado (con recorte o padding con \0)
    if (fgets(input, cantidad_a_leer + 1, stdin) == NULL) {
        free(input);
        return;
    }

    // Eliminar el '\n' si existe
    input[strcspn(input, "\n")] = '\0';

    // Buffer final con tamaño exacto
    char *buffer_final = calloc(cantidad_a_leer, sizeof(char));
    if (!buffer_final) {
        free(input);
        perror("calloc");
        return;
    }

    int len = strlen(input);

    if (len >= cantidad_a_leer) {
        //RECORTE
        memcpy(buffer_final, input, cantidad_a_leer);
    } else {
        //COPIA + PADDING con \0 (calloc ya lo hace porque inicializa con \0)
        memcpy(buffer_final, input, len);
    }

    //Enviar al Kernel Scheduler
    enviar_stdin_al_scheduler(fd_conexion, pid, buffer_final, cantidad_a_leer);

    free(input);
    free(buffer_final);
}

void *atender_solicitud(void *arg){
    int fd_conexion = *(int*)arg;

    t_paquete* solicitud_kernel_scheduler = recibir_paquete_socket(fd_conexion);

    if (solicitud_kernel_scheduler == NULL){
        log_error(logger, "Error al recibir solicitud");
        close(fd_conexion);
        return NULL;
    }

    switch (solicitud_kernel_scheduler->codigo_operacion){
        case OP_STDIN_REQUEST:
            atender_stdin(fd_conexion, solicitud_kernel_scheduler);
            break;

        default:
            log_error(logger,"Operacion desconocida");
            break;
    }

    eliminar_paquete(solicitud_kernel_scheduler);

    return NULL;
}