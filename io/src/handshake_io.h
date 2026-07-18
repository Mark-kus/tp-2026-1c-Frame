#ifndef HANDSHAKE_IO_H_
#define HANDSHAKE_IO_H_

#include <commons/log.h>
#include <commons/config.h>
#include <conexiones.h>

extern t_log* logger;
extern t_config* configuracion;

// tipo_interfaz: "STDIN", "STDOUT" o "SLEEP" (argv[2]). Se usa para que el
// Kernel Scheduler sepa, mediante el handshake de rol, qué tipo de IO es
// esta conexión.
int handshake_io(char *tipo_interfaz);

#endif