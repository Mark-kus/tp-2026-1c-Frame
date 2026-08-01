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

/**
 * Descripcion: Parsea un string con una línea de pseudocódigo (ej. "SET AX 1") y arma
 * una t_instruccion_decodificada: identifica el tipo de instrucción con la primera
 * palabra, junta el resto de los tokens como argumentos (separados por espacios,
 * tabs o saltos de línea), y calcula los metadatos de traducción de memoria
 * (requiere_traduccion y tamano_operacion) según el tipo.
 * @param instruccion String con la instrucción de pseudocódigo a decodificar.
 * @return Estructura t_instruccion_decodificada con el tipo, los argumentos y los
 * metadatos de traducción. Si instruccion es NULL o falla la alocación, devuelve una
 * estructura con tipo -1 y argumentos en NULL.
 */
t_instruccion_decodificada decode(char *instruccion);

/**
 * Descripcion: Libera la lista de argumentos (strings) devuelta por decode(), liberando
 * primero cada string y luego el arreglo de punteros.
 * @param argumentos Arreglo de strings a liberar.
 * @param cantidad Cantidad de elementos del arreglo.
 * @return No retorna valor (void).
 */
void liberar_argumentos(char **argumentos, int cantidad);

#endif