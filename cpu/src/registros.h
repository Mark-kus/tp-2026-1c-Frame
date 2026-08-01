#ifndef REGISTROS_H
#define REGISTROS_H

#include <structs.h>
#include <stdint.h>
#include <decode.h>
#include <commons/log.h>

extern t_log *logger;

/**
 * Descripcion: Devuelve un puntero al registro de 8 bits del PCB cuyo nombre coincide
 * con `nombre` (AX, BX, CX o DX).
 * @param nombre Nombre del registro de 8 bits buscado.
 * @param pcb Bloque de control del proceso cuyos registros se consultan.
 * @return Puntero al campo del registro dentro de pcb->registros, o NULL si el nombre no corresponde a un registro de 8 bits.
 */
uint8_t *obtener_registro_8(char *nombre, t_PCB *pcb);

/**
 * Descripcion: Devuelve un puntero al registro de 32 bits del PCB cuyo nombre coincide
 * con `nombre` (EAX, EBX, ECX, EDX, SI, DI o PC).
 * @param nombre Nombre del registro de 32 bits buscado.
 * @param pcb Bloque de control del proceso cuyos registros se consultan.
 * @return Puntero al campo del registro dentro de pcb->registros, o NULL si el nombre no corresponde a un registro de 32 bits.
 */
uint32_t *obtener_registro_32(char *nombre, t_PCB *pcb);

/**
 * Descripcion: Ejecuta la instrucción SET: asigna al registro indicado en el primer
 * argumento el valor entero indicado en el segundo argumento. Soporta tanto registros
 * de 8 bits como de 32 bits.
 * @param instruccion Instrucción decodificada con los argumentos [registro, valor].
 * @param pcb Bloque de control del proceso sobre el que se modifica el registro.
 * @return No retorna valor (void).
 */
void instruccion_set(t_instruccion_decodificada instruccion, t_PCB *pcb);

/**
 * Descripcion: Ejecuta la instrucción SUM: suma al registro indicado en el primer
 * argumento el valor del registro indicado en el segundo argumento, guardando el
 * resultado en el primero. Soporta tanto registros de 8 bits como de 32 bits (ambos
 * argumentos deben ser del mismo tamaño).
 * @param instruccion Instrucción decodificada con los argumentos [registro_destino, registro_origen].
 * @param pcb Bloque de control del proceso sobre el que se modifica el registro.
 * @return No retorna valor (void).
 */
void instruccion_sum(t_instruccion_decodificada instruccion, t_PCB *pcb);

/**
 * Descripcion: Ejecuta la instrucción SUB: resta al registro indicado en el primer
 * argumento el valor del registro indicado en el segundo argumento, guardando el
 * resultado en el primero. Soporta tanto registros de 8 bits como de 32 bits (ambos
 * argumentos deben ser del mismo tamaño).
 * @param instruccion Instrucción decodificada con los argumentos [registro_destino, registro_origen].
 * @param pcb Bloque de control del proceso sobre el que se modifica el registro.
 * @return No retorna valor (void).
 */
void instruccion_sub(t_instruccion_decodificada instruccion, t_PCB *pcb);

/**
 * Descripcion: Ejecuta la instrucción NOOP: no modifica ningún registro, sólo loguea
 * su ejecución.
 * @param pcb Bloque de control del proceso que ejecuta la instrucción (usado para el log).
 * @return No retorna valor (void).
 */
void instruccion_noop(t_PCB *pcb);

/**
 * Descripcion: Ejecuta la instrucción JNZ: si el registro indicado en el primer
 * argumento es distinto de cero, actualiza el Program Counter del proceso con el valor
 * numérico indicado en el segundo argumento. Soporta tanto registros de 8 bits como de
 * 32 bits.
 * @param instruccion Instrucción decodificada con los argumentos [registro, nuevo_pc].
 * @param pcb Bloque de control del proceso sobre el que se evalúa el registro y se actualiza el PC.
 * @return No retorna valor (void).
 */
void instruccion_jnz(t_instruccion_decodificada instruccion, t_PCB *pcb);

#endif