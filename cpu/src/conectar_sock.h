#ifndef CONECTAR_SOCK_H_
#define CONECTAR_SOCK_H_

#include <commons/log.h>

extern t_log *logger;

void *conectar_sock(void *fd_sock_ptr);

/**
 * Manda OP_IDENTIFICAR_CPU con el id de esta CPU. Se envía por el socket de despacho
 * y por el de interrupciones, que para el Scheduler son dos conexiones sin relación
 * aparente: el id es lo que le permite aparearlas.
 *
 * @param fd Socket ya con handshake hecho.
 * @param id_cpu Identificador de esta CPU (argv[2]).
 * @return 0 si se pudo enviar, -1 si no.
 */
int identificarse_ante_scheduler(int fd, const char *id_cpu);

#endif
