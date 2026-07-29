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
        // "EXIT" y no "TERMINATED": es el nombre que usa el modelo de 7 estados del
        // enunciado, y el log de cambio de estado es obligatorio.
        return "EXIT";
    default:
        // Nunca devolver NULL: este valor va directo a un %s de log_info.
        return "DESCONOCIDO";
    }
}
