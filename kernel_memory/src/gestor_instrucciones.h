#ifndef GESTOR_INSTRUCCIONES_H_
#define GESTOR_INSTRUCCIONES_H_

#include <stdint.h>
#include <commons/collections/dictionary.h>
#include <commons/collections/list.h>
#include <commons/config.h>
#include <commons/log.h>

extern t_log *logger;

void gestor_instrucciones_init(const char *scripts_basepath);
char *gestor_instrucciones_obtener(uint32_t pid, uint32_t pc);
void gestor_instrucciones_destroy(void);

#endif