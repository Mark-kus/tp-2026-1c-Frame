#include "funciones.h"

int string_a_entero(char* texto)
{
    char* fin;

    long valor =
        strtol(
            texto,
            &fin,
            10
        );

    if(*fin != '\0')
    {
        log_error(
            logger,
            "Número inválido: %s",
            texto
        );

        abort();
    }

    return (int) valor;
}
