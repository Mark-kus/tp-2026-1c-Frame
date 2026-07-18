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
 * Declaracion funcion de parseo que usará decode en el modulo de la cpu
 */
t_instruccion string_a_instruccion(char *str);

/**
 * Inverso de string_a_instruccion: dado el enum, devuelve el nombre tal cual
 * aparece en los pseudocódigos (ej: INST_MUTEX_LOCK -> "MUTEX_LOCK").
 * Se usa tanto para los logs de ejecución como para informarle al Kernel
 * Scheduler qué syscall se solicitó.
 */
const char *instruccion_a_string(t_instruccion tipo);

#endif