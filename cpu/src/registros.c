#include <registros.h>

// Buscamos abstraer la repeticion de "if(strcmp(arg, "AX") == 0)" en el execute
uint8_t *obtener_registro_8(char *nombre, t_PCB *pcb)
{
    if (strcmp(nombre, "AX") == 0)
        return &(pcb->registros.AX);

    if (strcmp(nombre, "BX") == 0)
        return &(pcb->registros.BX);

    if (strcmp(nombre, "CX") == 0)
        return &(pcb->registros.CX);

    if (strcmp(nombre, "DX") == 0)
        return &(pcb->registros.DX);

    return NULL;
}

uint32_t *obtener_registro_32(char *nombre, t_PCB *pcb)
{
    if (strcmp(nombre, "EAX") == 0)
        return &(pcb->registros.EAX);

    if (strcmp(nombre, "EBX") == 0)
        return &(pcb->registros.EBX);

    if (strcmp(nombre, "ECX") == 0)
        return &(pcb->registros.ECX);

    if (strcmp(nombre, "EDX") == 0)
        return &(pcb->registros.EDX);

    if (strcmp(nombre, "SI") == 0)
        return &(pcb->registros.SI);

    if (strcmp(nombre, "DI") == 0)
        return &(pcb->registros.DI);

    if (strcmp(nombre, "PC") == 0)
        return &(pcb->registros.PC);

    return NULL;
}

void instruccion_set(t_instruccion_decodificada instruccion, t_PCB *pcb)
{
    log_info(logger,
             "## PID: %d - Ejecutando: SET - %s %s",
             pcb->PID,
             instruccion.argumentos[0],
             instruccion.argumentos[1]);

    char *nombre_registro;
    char *valor_string;

    uint8_t *registro_8;
    uint32_t *registro_32;

    nombre_registro = instruccion.argumentos[0];
    valor_string = instruccion.argumentos[1];

    registro_8 = obtener_registro_8(nombre_registro, pcb);
    // Comprobamos el tipo de registro que tenemos (si normal o extendido)
    if (registro_8 != NULL)
    {
        *registro_8 = (uint8_t)atoi(valor_string);

        log_debug(logger, "## PID: %d - SET %s = %u", pcb->PID, nombre_registro, *registro_8);
        return;
    }

    registro_32 = obtener_registro_32(nombre_registro, pcb);

    if (registro_32 != NULL)
    {
        *registro_32 = (uint32_t)atoi(valor_string);

        log_debug(logger, "## PID: %d - SET %s = %u", pcb->PID, nombre_registro, *registro_32);

        return;
    }
}

void instruccion_sum(t_instruccion_decodificada instruccion, t_PCB *pcb)
{
    log_info(logger,
             "## PID: %d - Ejecutando: SUM - %s %s",
             pcb->PID,
             instruccion.argumentos[0],
             instruccion.argumentos[1]);

    uint8_t *destino_8;
    uint8_t *origen_8;

    uint32_t *destino_32;
    uint32_t *origen_32;

    // Nos fijamos que tipo de registro nos vino(si hay que hacer suma de 8 bits o de 32)
    // Si los punteros regresan en NULL es porque es de 32
    destino_8 = obtener_registro_8(instruccion.argumentos[0], pcb);
    origen_8 = obtener_registro_8(instruccion.argumentos[1], pcb);

    if (destino_8 != NULL && origen_8 != NULL)
    {
        *destino_8 = *destino_8 + *origen_8;
        return;
    }

    destino_32 = obtener_registro_32(instruccion.argumentos[0], pcb);
    origen_32 = obtener_registro_32(instruccion.argumentos[1], pcb);

    if (destino_32 != NULL && origen_32 != NULL)
    {
        *destino_32 = *destino_32 + *origen_32;
        return;
    }

    log_debug(logger, "## PID: %d - SUM: registro no reconocido", pcb->PID);
}

void instruccion_sub(t_instruccion_decodificada instruccion, t_PCB *pcb)
{
    log_info(logger,
             "## PID: %d - Ejecutando: SUB - %s %s",
             pcb->PID,
             instruccion.argumentos[0],
             instruccion.argumentos[1]);

    uint8_t *destino_8;
    uint8_t *origen_8;

    uint32_t *destino_32;
    uint32_t *origen_32;
    // Lo mismo aca, nos fijamos de que tipo son los registros. Tenemos que contemplar el tamaño de lo que nos viene.
    destino_8 = obtener_registro_8(instruccion.argumentos[0], pcb);
    origen_8 = obtener_registro_8(instruccion.argumentos[1], pcb);

    if (destino_8 != NULL && origen_8 != NULL)
    {
        *destino_8 = *destino_8 - *origen_8;
        return;
    }

    destino_32 = obtener_registro_32(instruccion.argumentos[0], pcb);
    origen_32 = obtener_registro_32(instruccion.argumentos[1], pcb);

    if (destino_32 != NULL && origen_32 != NULL)
    {
        *destino_32 = *destino_32 - *origen_32;
        return;
    }

    log_debug(logger, "## PID: %d - SUB: registro no reconocido", pcb->PID);
}

void instruccion_noop(t_PCB *pcb)
{
    log_info(logger,
             "## PID: %d - Ejecutando: NOOP",
             pcb->PID);
}

void instruccion_jnz(t_instruccion_decodificada instruccion, t_PCB *pcb)
{
    log_info(logger,
             "## PID: %d - Ejecutando: JNZ - %s %s",
             pcb->PID,
             instruccion.argumentos[0],
             instruccion.argumentos[1]);

    uint8_t *registro_8;
    uint32_t *registro_32;

    registro_8 = obtener_registro_8(instruccion.argumentos[0], pcb);

    if (registro_8 != NULL)
    {
        if (*registro_8 != 0)
        {
            pcb->registros.PC = atoi(instruccion.argumentos[1]);
        }

        return;
    }

    registro_32 = obtener_registro_32(instruccion.argumentos[0], pcb);

    if (registro_32 != NULL)
    {
        if (*registro_32 != 0)
        {
            pcb->registros.PC = atoi(instruccion.argumentos[1]);
        }

        return;
    }

    log_debug(logger, "## PID: %d - JNZ: registro no reconocido", pcb->PID);
}
