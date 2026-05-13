#include "decode.h"

void liberar_argumentos(char **argumentos, int cantidad)
{
    if (argumentos == NULL)
        return;

    for (int i = 0; i < cantidad; i++)
    {
        free(argumentos[i]);
    }

    free(argumentos);
}

t_instruccion_decodificada decode(char *instruccion)
{
    t_instruccion_decodificada resultado;

    resultado.tipo = -1;
    resultado.argumentos = NULL;
    resultado.cantidad_argumentos = 0;

    if (instruccion == NULL)
        return resultado;

    char *copia = strdup(instruccion);

    if (copia == NULL)
        return resultado;

    char *token = strtok(copia, " \n\t");

    if (token == NULL)
    {
        free(copia);
        return resultado;
    }

    resultado.tipo = string_a_instruccion(token);

    int capacidad = 4;

    resultado.argumentos = malloc(sizeof(char *) * capacidad);

    if (resultado.argumentos == NULL)
    {
        free(copia);
        return resultado;
    }

    int i = 0;

    while ((token = strtok(NULL, " \n\t")) != NULL)
    {
        if (i >= capacidad)
        {
            capacidad *= 2;

            char **temp = realloc(
                resultado.argumentos,
                sizeof(char *) * capacidad);

            if (temp == NULL)
            {
                liberar_argumentos(resultado.argumentos, i);
                free(copia);

                resultado.argumentos = NULL;
                return resultado;
            }

            resultado.argumentos = temp;
        }

        resultado.argumentos[i] = strdup(token);

        if (resultado.argumentos[i] == NULL)
        {
            liberar_argumentos(resultado.argumentos, i);
            free(copia);

            resultado.argumentos = NULL;
            return resultado;
        }

        i++;
    }

    resultado.cantidad_argumentos = i;

    free(copia);

    return resultado;
}