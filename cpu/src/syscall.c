#include "syscall.h"
#include <registros.h>
#include <stdio.h>
#include <string.h>

// Convierte el valor de un registro (de 8 o 32 bits) a un string numérico,
// reusando los mismos helpers que usan las instrucciones aritméticas.
static char *resolver_valor_registro(char *nombre_registro, t_PCB *pcb)
{
    uint8_t *registro_8 = obtener_registro_8(nombre_registro, pcb);
    if (registro_8 != NULL)
    {
        char *valor = malloc(4); // uint8_t: hasta 3 dígitos + '\0'
        snprintf(valor, 4, "%u", *registro_8);
        return valor;
    }

    uint32_t *registro_32 = obtener_registro_32(nombre_registro, pcb);
    if (registro_32 != NULL)
    {
        char *valor = malloc(11); // uint32_t: hasta 10 dígitos + '\0'
        snprintf(valor, 11, "%u", *registro_32);
        return valor;
    }

    return NULL;
}

// Arma la lista de argumentos que viajan al Scheduler. Para STDIN/STDOUT los
// argumentos son nombres de registro que hay que resolver a su valor, porque
// el Scheduler no tiene acceso a los registros de la CPU. El resto de las
// syscalls ya reciben literales (nombres de mutex, tamaños, prioridades, etc.)
// y se envían tal cual vinieron en el pseudocódigo.
static char **resolver_argumentos(t_instruccion_decodificada instruccion, t_PCB *pcb)
{
    if (instruccion.cantidad_argumentos == 0)
        return NULL;

    char **argumentos = malloc(sizeof(char *) * instruccion.cantidad_argumentos);
    int necesita_resolucion = (instruccion.tipo == INST_STDIN || instruccion.tipo == INST_STDOUT);

    for (int i = 0; i < instruccion.cantidad_argumentos; i++)
    {
        char *valor_resuelto = necesita_resolucion
                                    ? resolver_valor_registro(instruccion.argumentos[i], pcb)
                                    : NULL;

        argumentos[i] = (valor_resuelto != NULL) ? valor_resuelto : strdup(instruccion.argumentos[i]);
    }

    return argumentos;
}

static void liberar_argumentos_resueltos(char **argumentos, int cantidad)
{
    if (argumentos == NULL)
        return;

    for (int i = 0; i < cantidad; i++)
        free(argumentos[i]);

    free(argumentos);
}

// Junta los argumentos crudos (tal cual vinieron en el pseudocódigo) separados
// por espacio, para el log obligatorio de ejecución de la instrucción.
static char *unir_argumentos_para_log(char **argumentos, int cantidad)
{
    if (cantidad == 0)
        return strdup("");

    size_t largo_total = 1;
    for (int i = 0; i < cantidad; i++)
        largo_total += strlen(argumentos[i]) + 1;

    char *resultado = malloc(largo_total);
    resultado[0] = '\0';

    for (int i = 0; i < cantidad; i++)
    {
        strcat(resultado, argumentos[i]);
        if (i < cantidad - 1)
            strcat(resultado, " ");
    }

    return resultado;
}

// Arma el payload de OP_SYSCALL:
// [uint32_t PID][uint32_t largo_nombre][nombre][uint32_t cant_argumentos]
//   por cada argumento: [uint32_t largo_arg][arg]
static void *armar_payload_syscall(t_PCB *pcb, const char *nombre_syscall,
                                    char **argumentos, int cantidad_argumentos,
                                    uint32_t *size_out)
{
    uint32_t largo_nombre = (uint32_t)strlen(nombre_syscall);

    uint32_t size = sizeof(uint32_t)                 // PID
                    + sizeof(uint32_t) + largo_nombre // nombre
                    + sizeof(uint32_t);               // cant_argumentos

    uint32_t *largos_argumentos = NULL;
    if (cantidad_argumentos > 0)
        largos_argumentos = malloc(sizeof(uint32_t) * cantidad_argumentos);

    for (int i = 0; i < cantidad_argumentos; i++)
    {
        largos_argumentos[i] = (uint32_t)strlen(argumentos[i]);
        size += sizeof(uint32_t) + largos_argumentos[i];
    }

    void *stream = malloc(size);
    uint32_t offset = 0;

    memcpy((char *)stream + offset, &pcb->PID, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    memcpy((char *)stream + offset, &largo_nombre, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    memcpy((char *)stream + offset, nombre_syscall, largo_nombre);
    offset += largo_nombre;

    uint32_t cantidad = (uint32_t)cantidad_argumentos;
    memcpy((char *)stream + offset, &cantidad, sizeof(uint32_t));
    offset += sizeof(uint32_t);

    for (int i = 0; i < cantidad_argumentos; i++)
    {
        memcpy((char *)stream + offset, &largos_argumentos[i], sizeof(uint32_t));
        offset += sizeof(uint32_t);
        memcpy((char *)stream + offset, argumentos[i], largos_argumentos[i]);
        offset += largos_argumentos[i];
    }

    free(largos_argumentos);
    *size_out = size;
    return stream;
}

int procesar_syscall(t_instruccion_decodificada instruccion, t_PCB *pcb, int fd_memory, int fd_scheduler)
{
    const char *nombre_syscall = instruccion_a_string(instruccion.tipo);

    char *parametros_log = unir_argumentos_para_log(instruccion.argumentos, instruccion.cantidad_argumentos);
    log_info(logger, "## PID: %u - Ejecutando: %s - %s", pcb->PID, nombre_syscall, parametros_log);
    free(parametros_log);

    // Las syscalls nunca modifican el PC directamente, así que siempre se incrementa
    pcb->registros.PC++;

    if (guardar_contexto(fd_memory, pcb) == -1)
    {
        log_error(logger, "## PID: %u - Error al guardar contexto antes de syscall %s", pcb->PID, nombre_syscall);
        return -1;
    }

    char **argumentos_resueltos = resolver_argumentos(instruccion, pcb);

    uint32_t size;
    void *stream = armar_payload_syscall(pcb, nombre_syscall, argumentos_resueltos,
                                          instruccion.cantidad_argumentos, &size);

    liberar_argumentos_resueltos(argumentos_resueltos, instruccion.cantidad_argumentos);

    if (enviar_y_eliminar_paquete(fd_scheduler, OP_SYSCALL, stream, size) == -1)
    {
        log_error(logger, "## PID: %u - Error al enviar syscall %s al Kernel Scheduler", pcb->PID, nombre_syscall);
        return -1;
    }

    return 0;
}
