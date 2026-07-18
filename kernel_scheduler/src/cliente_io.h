#ifndef CLIENTE_IO_H_
#define CLIENTE_IO_H_

#include <stdbool.h>
#include <stdint.h>
#include <pthread.h>
#include <commons/log.h>
#include <commons/config.h>
#include <commons/collections/list.h>
#include <conexiones.h>
#include <sys/socket.h>
#include "structs.h"
#include "mensajes.h"

extern t_log *logger;
extern t_list *listado_io;

// Contexto de un módulo IO conectado (STDIN, STDOUT o SLEEP). A diferencia
// de las CPU, un módulo IO nunca manda nada por su cuenta: solo responde a
// lo que el Scheduler le pide, así que no hace falta un hilo de escucha
// dedicado por conexión (ver loop_escuchar_cpu) — cada syscall que necesita
// IO manda su pedido y espera la respuesta directamente sobre este fd.
typedef struct
{
    int fd;
    role_code tipo; // ROLE_IO_STDIN / ROLE_IO_STDOUT / ROLE_IO_SLEEP
    bool libre;     // protegido por io_global_mutex (interno de cliente_io.c)
} t_io_context;

// Inicializa el registro global de módulos IO. Llamar una sola vez al arrancar.
void iniciar_io_registro(void);

// Registra un módulo IO recién conectado (el handshake de rol ya fue
// validado por el caller).
void agregar_io(int fd, role_code tipo);

// Devuelve NULL si no hay ningún módulo del tipo pedido conectado.
// Si hay al menos uno pero todos están ocupados, bloquea hasta que se libere.
t_io_context *buscar_io_libre(role_code tipo);

// Libera un módulo IO reservado con buscar_io_libre() para que pueda
// atender otro pedido.
void liberar_io(t_io_context *io);

/**
 * Le pide al módulo IO de tipo SLEEP que espere `tiempo_sleep` milisegundos
 * para el proceso `pid`. Bloquea al caller hasta que el módulo IO confirma
 * que terminó (OP_SLEEP_END). Devuelve 0 en éxito, -1 en error de comunicación.
 */
int solicitar_sleep(t_io_context *io, uint32_t pid, uint32_t tiempo_sleep);

/**
 * Le pide al módulo IO de tipo STDOUT que imprima `texto` (`largo` bytes, ya
 * leído de la memoria del proceso) para el proceso `pid`. Bloquea al caller
 * hasta que el módulo IO confirma (OP_STDOUT_END). Devuelve 0 en éxito, -1 en
 * error de comunicación.
 */
int solicitar_stdout(t_io_context *io, uint32_t pid, char *texto, uint32_t largo);

/**
 * Le pide al módulo IO de tipo STDIN que lea `cantidad` caracteres por
 * teclado para el proceso `pid`. Bloquea al caller hasta que el módulo IO
 * responde. Devuelve un buffer malloc'd de `cantidad` bytes (el caller lo
 * libera) con lo leído, o NULL si hubo error de comunicación.
 */
char *solicitar_stdin(t_io_context *io, uint32_t pid, uint32_t cantidad);

#endif
