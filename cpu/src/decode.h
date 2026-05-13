#ifndef DECODE_H
#define DECODE_H

#include <string.h>
#include <stdlib.h>
#include <instrucciones.h>

typedef struct
{
    t_instruccion tipo;      // Tipo de la instruccion recibida en el string ej: SET
    char **argumentos;       // Lista de argumentos aun en formato string ["AX", "BX"]
    int cantidad_argumentos; // Cantidad de argumentos, osea tamaño de la lista

} t_instruccion_decodificada; // Esto lo hacemos para que execute no ande parseando strings, que le llegue limpia la instruccion.

t_instruccion_decodificada decode(char *instruccion);
void liberar_argumentos(char **argumentos, int cantidad);

#endif