#include "stdin.h"



void enviar_al_scheduler(int pid, char* buffer, int size) {
    // IMPLEMENTAR según tu TP (socket, cola, etc.)
    // Ejemplo:
    // send(socket_kernel, buffer, size, 0);
}


typedef struct {
    pid_t pid;
    int32_t cantidad_a_leer;
} stdin_response;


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
        //COPIA + PADDING con \0 (calloc ya lo hace)
        memcpy(buffer_final, input, len);
    }

    log_info(logger, "## PID: %d Fin de IO\n", pid);

    //Enviar al Kernel Scheduler
    enviar_al_scheduler(pid, buffer_final, cantidad);

    free(input);
    free(buffer_final);
    free(req);

    return NULL;
}