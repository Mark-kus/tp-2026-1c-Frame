#include "decode.h"

t_instruccion_decodificada decode(char *instruccion)
{
    t_instruccion_decodificada resultado;

    char *copia = strdup(instruccion);
    // Buscamos tokenizar el string de la instruccion. Leemos del config SUM AX BX => "SUM" "AX" "BX". El espacio nos hace cortar el substring
    char *token = strtok(copia, " ");
    resultado.tipo = string_a_instruccion(token);

    resultado.argumentos = malloc(sizeof(char *) * 5);

    int i = 0;
    // Ahora tokenizamos los argumentos:
    while ((token = strtok(NULL, " ")) != NULL)
    {
        resultado.argumentos[i] = strdup(token);
        i++;
    }

    resultado.cantidad_argumentos = i;

    free(copia);

    return resultado;
}