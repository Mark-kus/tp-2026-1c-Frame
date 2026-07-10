#ifndef REGISTROS_H
#define REGISTROS_H

#include <structs.h>
#include <stdint.h>
#include <decode.h>
#include <commons/log.h>

extern t_log *logger;

uint8_t *obtener_registro_8(char *nombre, t_PCB *pcb);
uint32_t *obtener_registro_32(char *nombre, t_PCB *pcb);
void instruccion_set(t_instruccion_decodificada instruccion, t_PCB *pcb);
void instruccion_sum(t_instruccion_decodificada instruccion, t_PCB *pcb);
void instruccion_sub(t_instruccion_decodificada instruccion, t_PCB *pcb);
void instruccion_noop(t_PCB *pcb);
void instruccion_jnz(t_instruccion_decodificada instruccion, t_PCB *pcb);

#endif