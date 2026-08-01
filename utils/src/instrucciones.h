#ifndef INSTRUCCIONES_H_
#define INSTRUCCIONES_H_

#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>
#include <netdb.h>
#include <commons/log.h>
#include <commons/collections/list.h>
#include <string.h>
#include <assert.h>

/**
 * Instrucciones de la cpu
 */

typedef enum
{
    INST_NOOP,
    INST_SET,
    INST_SUM,
    INST_SUB,
    INST_JNZ,
    INST_EXIT,
    INST_SLEEP,
    INST_STDOUT,
    INST_STDIN,
    INST_MOV_IN,
    INST_MOV_OUT,
    INST_COPY_MEM,
    INST_MUTEX_CREATE,
    INST_MUTEX_LOCK,
    INST_MUTEX_UNLOCK,
    INST_MEM_ALLOC,
    INST_MEM_FREE,
    INST_INIT_PROC
} t_instruccion;

/**
 * Descripcion: Parsea el nombre textual de una instrucción (tal como aparece en los
 * pseudocódigos, ej: "MUTEX_LOCK") y devuelve el valor del enum t_instruccion correspondiente.
 * Usada por decode en el módulo de la CPU.
 * @param str Nombre de la instrucción a parsear.
 * @return Valor de t_instruccion correspondiente al nombre recibido, o -1 si no coincide con ninguna instrucción conocida.
 */
t_instruccion string_a_instruccion(char *str);

/**
 * Descripcion: Inverso de string_a_instruccion: dado el enum, devuelve el nombre tal cual
 * aparece en los pseudocódigos (ej: INST_MUTEX_LOCK -> "MUTEX_LOCK"). Se usa tanto para
 * los logs de ejecución como para informarle al Kernel Scheduler qué syscall se solicitó.
 * @param tipo Valor del enum t_instruccion a convertir a texto.
 * @return Cadena constante con el nombre de la instrucción, o NULL si el valor no corresponde a ninguna instrucción conocida.
 */
const char *instruccion_a_string(t_instruccion tipo);

#endif