#ifndef EXECUTE_H
#define EXECUTE_H

#include <decode.h>
#include <structs.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <registros.h>
#include "mmu.h"

// Resultado de ejecutar una instrucción (relevante para las de memoria).
typedef enum
{
    MEM_OK,        // ejecución correcta (o instrucción que no toca memoria)
    MEM_SEG_FAULT, // la traducción dio Segmentation Fault
    MEM_ERROR,     // error de I/O con un stick (conexión, respuesta inválida, etc.)
} t_mem_status;

/**
 * Descripcion: Ejecuta una instrucción ya decodificada. Para MOV_IN/MOV_OUT/COPY_MEM
 * traduce la dirección lógica con la MMU y lee/escribe en los sticks correspondientes
 * (el socket de cada stick lo resuelve la MMU y viaja dentro de cada t_rango_fisico).
 * Para SET/SUM/SUB/JNZ/NOOP delega en las funciones de registros.h y devuelve MEM_OK.
 * Para tipos no implementados sólo loguea y devuelve MEM_OK.
 * @param instruccion Instrucción decodificada a ejecutar.
 * @param pcb Bloque de control del proceso, con sus registros y tabla de segmentos.
 * @return MEM_OK si la ejecución fue correcta (o la instrucción no toca memoria),
 * MEM_SEG_FAULT si la traducción de una dirección de memoria falló, MEM_ERROR si hubo
 * un error de I/O contra un stick.
 */
t_mem_status execute(t_instruccion_decodificada instruccion, t_PCB *pcb);

#endif