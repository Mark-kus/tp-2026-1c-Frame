#include <execute.h>

void execute(t_instruccion_decodificada instruccion, t_PCB *pcb)
{
    switch (instruccion.tipo)
    {
    case INST_SET:
        printf("Ejecutando SET\n");
        instruccion_set(instruccion, pcb);
        break;

    case INST_SUM:
        printf("Ejecutando SUM\n");
        instruccion_sum(instruccion, pcb);
        break;

    case INST_SUB:
        printf("Ejecutando SUB\n");
        instruccion_sub(instruccion, pcb);
        break;

    case INST_NOOP:
        instruccion_noop(pcb);
        break;

    case INST_JNZ:
        printf("Ejecutando JNZ\n");
        instruccion_jnz(instruccion, pcb);
        break;

    case INST_EXIT:
        printf("Ejecutando EXIT\n");
        break;

    default:

        printf("Instruccion no implementada\n");

        break;
    }
}