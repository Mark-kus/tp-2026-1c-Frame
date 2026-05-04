#include "stdin.h"

typedef struct {
    pid_t pid;
    int32_t cantidad_a_leer;
} stdin_response;


void* serializar_stdin_response(t_paquete* paquete, int bytes_totales) {
    void* magic = malloc(bytes_totales);
    int offset = 0;

    memcpy(magic + offset, &(paquete->codigo_operacion), sizeof(int));
    offset += sizeof(int);

    memcpy(magic + offset, &(paquete->buffer->size), sizeof(int));
    offset += sizeof(int);

    memcpy(magic + offset, paquete->buffer->stream, paquete->buffer->size);

    return magic;
}

void enviar_stdin(t_paquete* paquete, int socket) {
    // Le sumo el tamaño del código de operación y el tamaño del buffer al tamaño del stream para obtener el tamaño total a enviar
    int bytes_totales = paquete->buffer->size + 2 * sizeof(int);

    void* a_enviar = serializar_stdin_response(paquete, bytes_totales);

    send(socket, a_enviar, bytes_totales, 0);

    free(a_enviar);
}

void eliminar_paquete(t_paquete* paquete) {
    free(paquete->buffer->stream);
    free(paquete->buffer);
    free(paquete);
}

void enviar_stdin_al_scheduler(int socket, int pid, char* buffer, int cantidad) {

    t_paquete* paquete = malloc(sizeof(t_paquete));
    paquete->codigo_operacion = OP_STDIN_RESPONSE;

    paquete->buffer = malloc(sizeof(t_buffer));
    paquete->buffer->size = sizeof(int) * 2 + cantidad;
    paquete->buffer->stream = malloc(paquete->buffer->size);

    int offset = 0;

    // PID
    memcpy(paquete->buffer->stream + offset, &pid, sizeof(int));
    offset += sizeof(int);

    // CANTIDAD
    memcpy(paquete->buffer->stream + offset, &cantidad, sizeof(int));
    offset += sizeof(int);

    // BUFFER
    memcpy(paquete->buffer->stream + offset, buffer, cantidad);

    enviar_stdin(paquete, socket);

    eliminar_paquete(paquete);
}

void *atender_stdin(void *arg) {
    int fd_conexion = *(int*)arg;

    //Recervo memoria para alojar la solicitud del Kernel Scheduler (PID y cantidad a leer)
    stdin_response *req = malloc(sizeof(struct stdin_response));
    if (!req) {
        logger_error(logger, "Error al allocar memoria para solicitud de IO");
        return NULL;
    }

    //Recibo la solicitud del Kernel Scheduler con el PID y la cantidad de caracteres a leer
    int bytes = recv(fd_conexion, req, sizeof(struct stdin_response), MSG_WAITALL);
    if (bytes <= 0) {
        free(req);
        logger_error(logger, "Error al recibir solicitud de IO del Kernel Scheduler");
        return NULL;
    }

    //Descompongo la solicitud
    int pid = req->pid;
    int cantidad = req->cantidad_a_leer;
    
    log_info(logger, "## PID: %d Inicio de IO\n", pid);
    log_info(logger, "## PID: %d Ingrese %d caracteres:\n", pid, cantidad);

    //Re
    char *input = malloc(1024);   
    if (!input) {
        perror("malloc");
        logger_error(logger, "Error al allocar memoria para input de IO");
        return NULL;
    }
    
    //Copiar el input a un buffer del tamaño solicitado (con recorte o padding con \0)
    if (fgets(input, cantidad, stdin) == NULL) {
        free(input);
        return NULL;
    }

    // Eliminar el '\n' si existe
    input[strcspn(input, "\n")] = '\0';

    // Buffer final con tamaño exacto
    char *buffer_final = calloc(cantidad, sizeof(char));
    if (!buffer_final) {
        free(input);
        perror("calloc");
        return NULL;
    }

    int len = strlen(input);

    if (len >= cantidad) {
        //RECORTE
        memcpy(buffer_final, input, cantidad);
    } else {
        //COPIA + PADDING con \0 (calloc ya lo hace porque inicializa con \0)
        memcpy(buffer_final, input, len);
    }

    log_info(logger, "## PID: %d Fin de IO\n", pid);

    //Enviar al Kernel Scheduler
    enviar_stdin_al_scheduler(fd_conexion, pid, buffer_final, cantidad);

    free(input);
    free(buffer_final);
    free(req);

    return NULL;
}