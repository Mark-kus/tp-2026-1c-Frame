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

    // Metadatos de acceso a memoria (MOV_IN, MOV_OUT, COPY_MEM).
    // La dirección lógica NO se guarda acá: vive en un registro (SI/DI) y se lee
    // del PCB en runtime, por eso decode no la puede pre-calcular.
    bool requiere_traduccion;  // true para MOV_IN, MOV_OUT, COPY_MEM
    uint32_t tamano_operacion; // MOV_IN/OUT: tamaño del registro de datos (1 u 4).
                               // COPY_MEM: 0 (el tamaño es el valor de un registro, se lee en runtime).
} t_instruccion_decodificada; // Esto lo hacemos para que execute no ande parseando strings, que le llegue limpia la instruccion.

t_instruccion_decodificada decode(char *instruccion);
void liberar_argumentos(char **argumentos, int cantidad);

#endif