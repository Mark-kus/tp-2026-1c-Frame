#ifndef DECODE_H
#define DECODE_H

#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include <stdint.h>
#include <instrucciones.h>

typedef struct
{
    t_instruccion tipo;      // Tipo de la instruccion recibida en el string ej: SET
    char **argumentos;       // Lista de argumentos aun en formato string ["AX", "BX"]
    int cantidad_argumentos; // Cantidad de argumentos, osea tamaño de la lista

    // Metadatos de traducción de dirección lógica → física (para MOV_IN, MOV_OUT)
    bool requiere_traduccion;  // true si la instrucción usa una dir. lógica
    uint32_t dir_logica;       // dir. lógica ya parseada (solo si requiere_traduccion)
    uint32_t tamano_operacion; // bytes involucrados (1 u 4 según el registro)
} t_instruccion_decodificada; // Esto lo hacemos para que execute no ande parseando strings, que le llegue limpia la instruccion.

t_instruccion_decodificada decode(char *instruccion);
void liberar_argumentos(char **argumentos, int cantidad);

#endif