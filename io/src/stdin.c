#include "stdin.h"

void enviar_stdin_al_scheduler(int socket, int pid, char* buffer, int cantidad) {
    uint32_t size = sizeof(int) * 2 + (uint32_t)cantidad;
    void *stream = malloc(size);
    if (stream == NULL) {
        log_error(logger, "Error al allocar memoria para el stream de IO");
        return;
    }

    int offset = 0;
    memcpy((char*)stream + offset, &pid, sizeof(int));
    offset += sizeof(int);
    memcpy((char*)stream + offset, &cantidad, sizeof(int));
    offset += sizeof(int);
    memcpy((char*)stream + offset, buffer, cantidad);

    enviar_y_eliminar_paquete(socket, OP_STDIN_RESPONSE, stream, size);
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
    
    log_info(logger, "## PID: %d - Inicio de IO", pid);
    log_info(logger, "## PID: %d - Ingrese %d caracteres:", pid, cantidad_a_leer);
    //Copiar el input a un buffer del tamaño solicitado (con recorte o padding con \0)
    if (fgets(input, cantidad_a_leer + 1, stdin) == NULL) {
        free(input);
        return;
    }

    // Si el usuario escribió MÁS de lo pedido, fgets dejó el sobrante en el buffer de
    // stdin y la próxima lectura se lo comería en vez de pedirle texto de nuevo: se veían
    // IO que "no preguntaban nada" y contenidos partidos entre dos procesos distintos.
    // El enunciado pide cortar el contenido al tamaño solicitado, así que el resto de la
    // línea se descarta.
    if (strchr(input, '\n') == NULL) {
        int sobrante;
        while ((sobrante = getchar()) != '\n' && sobrante != EOF)
            ;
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

    log_info(logger, "## PID: %d - Fin de IO", pid);

    free(input);
    free(buffer_final);
}

