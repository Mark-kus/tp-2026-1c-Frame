#ifndef GESTOR_CONTEXTO_H_
#define GESTOR_CONTEXTO_H_

#include <stdint.h>
#include <commons/collections/dictionary.h>
#include <commons/log.h>
#include <structs.h>

extern t_log *logger;

void gestor_contexto_init(void);
void gestor_contexto_guardar(uint32_t pid, t_registros registros);
t_registros gestor_contexto_obtener(uint32_t pid);

/** Descarta el contexto guardado de un PID (el proceso termino). */
void gestor_contexto_liberar(uint32_t pid);

void gestor_contexto_destroy(void);

#endif
