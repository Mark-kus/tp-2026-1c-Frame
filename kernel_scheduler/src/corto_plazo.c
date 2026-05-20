#include "corto_plazo.h"


int planificador_de_string_a_enum(const char *codigo)
{
    if (strcmp(codigo, "FIFO") == 0)
        return FIFO;
    else if (strcmp(codigo, "RR") == 0)
        return RR;
    else if (strcmp(codigo, "CMN") == 0)
        return CMN;
    else
        return -1; // Código no reconocido
}

char* planificador_de_enum_a_string(int codigo)
{
    switch (codigo)
    {
    case FIFO:
        return "FIFO";
    case RR:
        return "RR";
    case CMN:
        return "CMN";
    default:
        return "DESCONOCIDO";
    }
}

void inicializar_planificador(t_algoritmo_planificacion algoritmo)
{
    switch (algoritmo)
    {
    case FIFO:
        // Inicializar estructuras para FIFO
        break;
    case RR:
        // Inicializar estructuras para Round Robin
        break;
    case CMN:
        // Inicializar estructuras para CMN
        break;
    default:
        log_error(logger, "Algoritmo de planificación desconocido: %d", algoritmo);
        break;
    }
}

void ejecutar_fifo(t_PCB *pcb)
{
    // Implementación del algoritmo FIFO
}

void ejecutar_rr(t_PCB *pcb, int quantum)
{
    // Implementación del algoritmo Round Robin
}

void ejecutar_cmn(t_PCB *pcb)
{
    // Implementación del algoritmo CMN
}