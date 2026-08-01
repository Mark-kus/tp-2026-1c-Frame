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

/**
 * Descripcion: Inicializa el registro global de módulos IO (listado_io). Llamar
 * una sola vez al arrancar el Scheduler.
 * @return No retorna valor (void).
 */
void iniciar_io_registro(void);

/**
 * Descripcion: Registra un módulo IO recién conectado (el handshake de rol ya fue
 * validado por el caller), agregándolo a listado_io como libre.
 * @param fd Socket del módulo IO ya conectado.
 * @param tipo Tipo de módulo IO (ROLE_IO_STDIN, ROLE_IO_STDOUT o ROLE_IO_SLEEP).
 * @return No retorna valor (void).
 */
void agregar_io(int fd, role_code tipo);

/**
 * Descripcion: Busca un módulo IO libre del tipo pedido y lo marca ocupado. Si
 * hay al menos uno registrado de ese tipo pero todos están ocupados, bloquea al
 * caller hasta que alguno se libere.
 * @param tipo Tipo de módulo IO buscado.
 * @return Contexto del módulo IO reservado, o NULL si no hay ninguno registrado de ese tipo.
 */
t_io_context *buscar_io_libre(role_code tipo);

/**
 * Descripcion: Libera un módulo IO reservado con buscar_io_libre() para que pueda
 * atender otro pedido, y despierta a quien esté esperando uno libre.
 * @param io Contexto del módulo IO a liberar.
 * @return No retorna valor (void).
 */
void liberar_io(t_io_context *io);

/**
 * Descripcion: Le pide al módulo IO de tipo SLEEP que espere `tiempo_sleep`
 * milisegundos para el proceso `pid`. Bloquea al caller hasta que el módulo IO
 * confirma que terminó (OP_SLEEP_END).
 * @param io Contexto del módulo IO de tipo SLEEP reservado.
 * @param pid Proceso para el que se pide la espera.
 * @param tiempo_sleep Tiempo a esperar, en milisegundos.
 * @return 0 en éxito, -1 en error de comunicación.
 */
int solicitar_sleep(t_io_context *io, uint32_t pid, uint32_t tiempo_sleep);

/**
 * Descripcion: Le pide al módulo IO de tipo STDOUT que imprima `texto` (`largo`
 * bytes, ya leído de la memoria del proceso) para el proceso `pid`. Bloquea al
 * caller hasta que el módulo IO confirma (OP_STDOUT_END).
 * @param io Contexto del módulo IO de tipo STDOUT reservado.
 * @param pid Proceso dueño del contenido a imprimir.
 * @param texto Buffer con el contenido a imprimir.
 * @param largo Cantidad de bytes de `texto`.
 * @return 0 en éxito, -1 en error de comunicación.
 */
int solicitar_stdout(t_io_context *io, uint32_t pid, char *texto, uint32_t largo);

/**
 * Descripcion: Le pide al módulo IO de tipo STDIN que lea `cantidad` caracteres
 * por teclado para el proceso `pid`. Bloquea al caller hasta que el módulo IO
 * responde.
 * @param io Contexto del módulo IO de tipo STDIN reservado.
 * @param pid Proceso para el que se pide la lectura.
 * @param cantidad Cantidad de caracteres a leer.
 * @return Buffer malloc'd (el caller lo libera) con lo leído, o NULL si hubo error de comunicación.
 */
char *solicitar_stdin(t_io_context *io, uint32_t pid, uint32_t cantidad);

#endif
