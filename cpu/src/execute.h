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

// Ejecuta la instrucción. Para MOV_IN/MOV_OUT/COPY_MEM usa la MMU y los sticks
// El socket de cada stick lo resuelve la MMU y viaja dentro de cada t_rango_fisico.
// Para el resto (SET/SUM/SUB/JNZ/NOOP) devuelve MEM_OK.
t_mem_status execute(t_instruccion_decodificada instruccion, t_PCB *pcb);

#endif