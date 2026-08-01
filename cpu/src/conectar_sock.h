#ifndef CONECTAR_SOCK_H_
#define CONECTAR_SOCK_H_

#include <commons/log.h>

extern t_log *logger;

/**
 * Descripcion: Hilo que realiza el handshake de cliente contra un socket ya conectado
 * (recibido por parámetro) y luego lo cierra. Se usa como rutina de pthread para
 * validar la conexión contra un servidor.
 * @param fd_sock_ptr Puntero a un int con el file descriptor del socket ya conectado
 * (se libera con free() al finalizar).
 * @return NULL siempre (valor de retorno requerido por la firma de pthread).
 */
void *conectar_sock(void *fd_sock_ptr);

/**
 * Descripcion: Manda OP_IDENTIFICAR_CPU con el id de esta CPU. Se envía a TODOS los
 * módulos con los que la CPU habla: al Scheduler (despacho e interrupciones, dos
 * conexiones que el id permite aparear) y a Kernel Memory y Memory Sticks (lo necesitan
 * para el log obligatorio "## CPU <ID CPU> Conectada", ya que sólo conocen el fd del
 * socket, que no identifica a la CPU y cambia en cada corrida).
 * @param fd Socket ya con handshake hecho.
 * @param id_cpu Identificador de esta CPU (argv[2]).
 * @return 0 si se pudo enviar, -1 si no.
 */
int identificarse_como_cpu(int fd, const char *id_cpu);

#endif
