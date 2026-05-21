#include <execute.h>

void execute(t_instruccion_decodificada instruccion, t_PCB *pcb)
{
    switch (instruccion.tipo)
    {
    case INST_SET:
        instruccion_set(instruccion, pcb);
        break;

    case INST_SUM:
        instruccion_sum(instruccion, pcb);
        break;

    case INST_SUB:
        instruccion_sub(instruccion, pcb);
        break;

    case INST_NOOP:
        instruccion_noop(pcb);
        break;

    case INST_JNZ:
        instruccion_jnz(instruccion, pcb);
        break;

    case INST_EXIT:
        log_info(logger, "## PID: %d - Ejecutando: EXIT", pcb->PID);
        break;

    default:
        log_debug(logger, "## PID: %d - Instruccion no implementada: %d", pcb->PID, instruccion.tipo);
        break;
    }
}