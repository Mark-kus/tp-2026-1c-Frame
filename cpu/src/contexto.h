#ifndef CONTEXTO_H_
#define CONTEXTO_H_

#include <commons/log.h>
#include <mensajes.h>
#include <structs.h>

extern t_log *logger;

int solicitar_contexto(int fd_memory, uint32_t pid, t_PCB *pcb);

#endif
