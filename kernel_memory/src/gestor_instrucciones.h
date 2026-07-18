#ifndef GESTOR_INSTRUCCIONES_H_
#define GESTOR_INSTRUCCIONES_H_

#include <stdint.h>
#include <commons/collections/dictionary.h>
#include <commons/collections/list.h>
#include <commons/config.h>
#include <commons/log.h>
#include <structs.h>
#include <mensajes.h>

extern t_log *logger;

void gestor_instrucciones_init(const char *scripts_basepath);
int gestor_instrucciones_cargar(uint32_t pid, const char *path_relativo);
char *gestor_instrucciones_obtener(uint32_t pid, uint32_t pc);

/** Descarta el pseudocodigo cargado de un PID (el proceso termino). */
void gestor_instrucciones_liberar(uint32_t pid);
void gestor_instrucciones_destroy(void);
int enviar_ok_memoria(int fd_conexion);
int enviar_error_memoria(int fd_conexion);

#endif