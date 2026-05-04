#ifndef STDIN_H_
#define STDIN_H_

#include "log.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern t_log *logger;

void enviar_al_scheduler(int pid, char* buffer, int size);
void *atender_stdin(void *arg);

#endif // STDIN_H_