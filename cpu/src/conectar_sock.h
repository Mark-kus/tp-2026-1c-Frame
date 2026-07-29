#ifndef CONECTAR_SOCK_H_
#define CONECTAR_SOCK_H_

#include <commons/log.h>

extern t_log *logger;

void *conectar_sock(void *fd_sock_ptr);

/**
 * Manda OP_IDENTIFICAR_CPU con el id de esta CPU.
 *
 * Se envía a TODOS los módulos con los que la CPU habla:
 *  - Scheduler (despacho e interrupciones): son dos conexiones que para el Scheduler no
 *    tienen relación aparente, y el id es lo que le permite aparearlas.
 *  - Kernel Memory y Memory Sticks: lo necesitan para el log obligatorio
 *    "## CPU <ID CPU> Conectada". Sin esto sólo conocen el fd del socket, que no es un
 *    identificador de CPU y cambia en cada corrida.
 *
 * @param fd Socket ya con handshake hecho.
 * @param id_cpu Identificador de esta CPU (argv[2]).
 * @return 0 si se pudo enviar, -1 si no.
 */
int identificarse_como_cpu(int fd, const char *id_cpu);

#endif
