#include "decode.h"

// Devuelve el tamaño en bytes que ocupa un registro por su nombre.
// AX/BX/CX/DX son de 1 byte; el resto (EAX/EBX/ECX/EDX/SI/DI/PC) son de 4.
static uint32_t tamano_por_registro(const char *nombre)
{
    if (nombre == NULL)
        return 0;

    if (strcmp(nombre, "AX") == 0 || strcmp(nombre, "BX") == 0 ||
        strcmp(nombre, "CX") == 0 || strcmp(nombre, "DX") == 0)
        return 1;

    return 4;
}

// Marca si la instrucción accede a memoria. La dirección lógica NO se calcula acá:
// vive en un registro (SI/DI) que se lee del PCB en runtime dentro de execute.
static void analizar_traduccion(t_instruccion_decodificada *inst)
{
    inst->requiere_traduccion = false;
    inst->tamano_operacion = 0;

    if (inst->argumentos == NULL || inst->cantidad_argumentos < 1)
        return;

    switch (inst->tipo)
    {
    case INST_MOV_IN:
        // MOV_IN <reg_datos>: lee de la dir. lógica de SI, guarda en <reg_datos>.
        // El tamaño de la operación es el tamaño del registro de datos.
        inst->requiere_traduccion = true;
        inst->tamano_operacion = tamano_por_registro(inst->argumentos[0]);
        break;

    case INST_MOV_OUT:
        // MOV_OUT <reg_datos>: escribe el valor de <reg_datos> en la dir. lógica de DI.
        inst->requiere_traduccion = true;
        inst->tamano_operacion = tamano_por_registro(inst->argumentos[0]);
        break;

    case INST_COPY_MEM:
        // COPY_MEM <reg_tamano>: copia de la dir. de SI a la de DI, tantos bytes como
        // el VALOR del registro <reg_tamano>. El tamaño se resuelve en runtime.
        inst->requiere_traduccion = true;
        inst->tamano_operacion = 0;
        break;

    default:
        break;
    }
}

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
    resultado.requiere_traduccion = false;
    resultado.tamano_operacion = 0;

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

    analizar_traduccion(&resultado);

    return resultado;
}