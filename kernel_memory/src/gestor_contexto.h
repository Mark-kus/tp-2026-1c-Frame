#ifndef GESTOR_CONTEXTO_H_
#define GESTOR_CONTEXTO_H_

#include <stdint.h>
#include <commons/collections/dictionary.h>
#include <commons/log.h>
#include <structs.h>

extern t_log *logger;

/**
 * Descripcion: Inicializa (o reinicializa, destruyendo lo que hubiera) el diccionario que
 * guarda el contexto de ejecución (registros) de cada PID, indexado por PID como string.
 * @return No retorna valor (void).
 */
void gestor_contexto_init(void);

/**
 * Descripcion: Guarda (o reemplaza si ya existía) el contexto de registros de un PID en el diccionario, de forma thread-safe.
 * @param pid Identificador del proceso cuyo contexto se guarda.
 * @param registros Estructura con los valores de los registros de CPU a persistir para ese PID.
 * @return No retorna valor (void).
 */
void gestor_contexto_guardar(uint32_t pid, t_registros registros);

/**
 * Descripcion: Obtiene una copia del contexto de registros guardado para un PID. Si el PID
 * no tiene contexto todavía, crea e inserta uno en cero y devuelve ese valor inicial.
 * @param pid Identificador del proceso cuyo contexto se quiere obtener.
 * @return Estructura t_registros con los valores guardados para el PID (o en cero si no existía).
 */
t_registros gestor_contexto_obtener(uint32_t pid);

/**
 * Descripcion: Descarta el contexto guardado de un PID (el proceso terminó), liberando la memoria asociada.
 * @param pid Identificador del proceso cuyo contexto se libera.
 * @return No retorna valor (void).
 */
void gestor_contexto_liberar(uint32_t pid);

/**
 * Descripcion: Destruye por completo el diccionario de contextos, liberando todas las entradas guardadas.
 * @return No retorna valor (void).
 */
void gestor_contexto_destroy(void);

#endif
