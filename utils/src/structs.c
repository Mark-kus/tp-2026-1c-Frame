#include "structs.h"

const char *estado_to_string(t_estado_proceso estado)
{
    switch (estado)
    {
    case NUEVO:
        return "NEW";
    case LISTO:
        return "READY";
    case EJECUTANDO:
        return "EXEC";
    case BLOQUEADO:
        return "BLOCK";
    case SUSPENDIDO_LISTO:
        return "SUSP. READY";
    case SUSPENDIDO_BLOQUEADO:
        return "SUSP. BLOCK";
    case TERMINADO:

        return "EXIT";
    default:

        return "DESCONOCIDO";
    }
}
