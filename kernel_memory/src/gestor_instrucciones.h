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

/**
 * Descripcion: Inicializa (o reinicializa, destruyendo lo que hubiera) el diccionario de
 * pseudocódigos por PID y guarda el path base desde donde se resuelven los paths relativos de los scripts.
 * @param scripts_basepath Directorio base a partir del cual se arman los paths completos de los archivos de pseudocódigo.
 * @return No retorna valor (void).
 */
void gestor_instrucciones_init(const char *scripts_basepath);

/**
 * Descripcion: Lee el archivo de pseudocódigo indicado por el path relativo (concatenado al basepath),
 * lo separa en líneas y guarda esa lista de instrucciones asociada al PID en el diccionario (thread-safe).
 * @param pid Identificador del proceso al que pertenece el pseudocódigo.
 * @param path_relativo Path relativo al basepath configurado del archivo de pseudocódigo a cargar.
 * @return 0 si se pudo cargar el archivo correctamente, -1 si hubo algún error (path nulo, archivo inexistente, etc).
 */
int gestor_instrucciones_cargar(uint32_t pid, const char *path_relativo);

/**
 * Descripcion: Devuelve la línea de pseudocódigo correspondiente al program counter de un PID ya cargado.
 * @param pid Identificador del proceso cuya instrucción se busca.
 * @param pc Número de línea (program counter) de la instrucción a obtener.
 * @return Puntero a la cadena con la instrucción encontrada, o NULL si el PID no tiene pseudocódigo cargado o el pc está fuera de rango.
 */
char *gestor_instrucciones_obtener(uint32_t pid, uint32_t pc);

/**
 * Descripcion: Descarta el pseudocódigo cargado de un PID (el proceso terminó), liberando la lista de instrucciones asociada.
 * @param pid Identificador del proceso cuyo pseudocódigo se libera.
 * @return No retorna valor (void).
 */
void gestor_instrucciones_liberar(uint32_t pid);

/**
 * Descripcion: Destruye por completo el diccionario de pseudocódigos por PID y libera el path base guardado.
 * @return No retorna valor (void).
 */
void gestor_instrucciones_destroy(void);

/**
 * Descripcion: Arma y envía un paquete OP_OK vacío (con un int en 0 de payload) por la conexión indicada, como respuesta genérica de éxito a un pedido de memoria.
 * @param fd_conexion File descriptor del socket por el que se envía la respuesta.
 * @return El resultado de enviar_y_eliminar_paquete (>0 si se pudo enviar), o -1 si no se pudo reservar memoria para el payload.
 */
int enviar_ok_memoria(int fd_conexion);

/**
 * Descripcion: Arma y envía un paquete OP_ERROR vacío (con un int en 0 de payload) por la conexión indicada, como respuesta genérica de error a un pedido de memoria.
 * @param fd_conexion File descriptor del socket por el que se envía la respuesta.
 * @return El resultado de enviar_y_eliminar_paquete (>0 si se pudo enviar), o -1 si no se pudo reservar memoria para el payload.
 */
int enviar_error_memoria(int fd_conexion);

#endif