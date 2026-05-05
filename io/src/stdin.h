#ifndef STDIN_H_
#define STDIN_H_

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <structs.h>
#include <commons/log.h>
#include <sys/socket.h>

extern t_log *logger;

void enviar_stdin_al_scheduler(int socket, int pid, char* buffer, int cantidad);
void* serializar_stdin_response(t_paquete* paquete, int bytes_totales);
void enviar_stdin(t_paquete* paquete, int socket);
void eliminar_paquete(t_paquete* paquete);
void *atender_stdin(void *arg);

#endif // STDIN_H_