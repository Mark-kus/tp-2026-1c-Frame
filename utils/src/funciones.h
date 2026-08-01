#ifndef FUNCIONES_H_
#define FUNCIONES_H_

#include <commons/log.h>
#include <stdlib.h>

extern t_log *logger;

/**
 * Descripcion: Convierte una cadena a su valor entero mediante strtol (base 10), abortando
 * la ejecución (con log de error) si la cadena contiene caracteres no numéricos.
 * @param texto Cadena a convertir a entero.
 * @return Valor entero representado por la cadena.
 */
int string_a_entero(char* texto);


#endif