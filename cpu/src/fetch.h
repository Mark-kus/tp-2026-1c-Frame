#ifndef FETCH_H
#define FETCH_H

#include <stdint.h>
#include <commons/log.h>
#include <mensajes.h>
#include <structs.h>

extern t_log *logger;

/**
 * Solicita al Kernel Memory la instrucción en la posición `pc` del proceso `pid`.
 * Loguea el fetch con el formato obligatorio del enunciado.
 *
 * @param fd_memoria  File descriptor de la conexión abierta con Kernel Memory.
 * @param pid         PID del proceso en ejecución.
 * @param pc          Valor actual del Program Counter.
 * @return            String con la instrucción recibida (el caller debe liberarlo con free()),
 *                    o NULL si hubo error de comunicación.
 */
char *fetch(int fd_memoria, uint32_t pid, uint32_t pc);

#endif
