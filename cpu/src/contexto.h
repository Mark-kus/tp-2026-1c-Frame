#ifndef CONTEXTO_H_
#define CONTEXTO_H_

#include <commons/log.h>
#include <mensajes.h>
#include <structs.h>
#include "interrupt.h"

extern t_log *logger;

int solicitar_contexto(int fd_memory, uint32_t pid, t_PCB *pcb);
int guardar_contexto(int fd_memory, uint32_t pid, t_registros registros);
void devolver_proceso_al_scheduler(int fd_scheduler, uint32_t pid, t_motivo_retorno motivo);

#endif
