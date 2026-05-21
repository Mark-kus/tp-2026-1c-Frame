#include "structs.h"

// Este archivo contiene implementaciones utilitarias para estructuras del sistema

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
        return "TERMINATED";
    default:
        return "UNKNOWN";
    }
}
