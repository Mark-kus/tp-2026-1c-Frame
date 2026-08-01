#ifndef HANDSHAKE_IO_H_
#define HANDSHAKE_IO_H_

#include <commons/log.h>
#include <commons/config.h>
#include <conexiones.h>

extern t_log* logger;
extern t_config* configuracion;

/**
 * Descripcion: Establece la conexión de este proceso IO con el Kernel Scheduler (obteniendo IP/puerto desde la configuración) y realiza el handshake de rol correspondiente según el tipo de interfaz ("STDIN", "STDOUT" o "SLEEP").
 * @param tipo_interfaz Cadena con el tipo de interfaz IO ("STDIN", "STDOUT" o "SLEEP", recibido por argv[2]) usada para determinar el rol a informar en el handshake.
 * @return El file descriptor de la conexión establecida con el Kernel Scheduler, o -1 si falló la conexión o el handshake.
 */
int handshake_io(char *tipo_interfaz);

#endif