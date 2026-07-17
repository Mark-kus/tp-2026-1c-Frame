#include "instrucciones.h"

// Matchea el string recibido con la instruccion correspondiente del enum.
t_instruccion string_a_instruccion(char *str)
{
    if (strcmp(str, "SET") == 0)
        return INST_SET;
    if (strcmp(str, "SUM") == 0)
        return INST_SUM;
    if (strcmp(str, "SUB") == 0)
        return INST_SUB;
    if (strcmp(str, "EXIT") == 0)
        return INST_EXIT;
    if (strcmp(str, "NOOP") == 0)
        return INST_NOOP;
    if (strcmp(str, "JNZ") == 0)
        return INST_JNZ;
    if (strcmp(str, "SLEEP") == 0)
        return INST_SLEEP;
    if (strcmp(str, "STDOUT") == 0)
        return INST_STDOUT;
    if (strcmp(str, "STDIN") == 0)
        return INST_STDIN;
    if (strcmp(str, "MOV_IN") == 0)
        return INST_MOV_IN;
    if (strcmp(str, "MOV_OUT") == 0)
        return INST_MOV_OUT;
    if (strcmp(str, "COPY_MEM") == 0)
        return INST_COPY_MEM;
    if (strcmp(str, "MUTEX_CREATE") == 0)
        return INST_MUTEX_CREATE;
    if (strcmp(str, "MUTEX_LOCK") == 0)
        return INST_MUTEX_LOCK;
    if (strcmp(str, "MUTEX_UNLOCK") == 0)
        return INST_MUTEX_UNLOCK;
    if (strcmp(str, "MEM_ALLOC") == 0)
        return INST_MEM_ALLOC;
    if (strcmp(str, "MEM_FREE") == 0)
        return INST_MEM_FREE;
    if (strcmp(str, "INIT_PROC") == 0)
        return INST_INIT_PROC;

    return -1;
}

const char *instruccion_a_string(t_instruccion tipo)
{
    switch (tipo)
    {
    case INST_NOOP:
        return "NOOP";
    case INST_SET:
        return "SET";
    case INST_SUM:
        return "SUM";
    case INST_SUB:
        return "SUB";
    case INST_JNZ:
        return "JNZ";
    case INST_EXIT:
        return "EXIT";
    case INST_SLEEP:
        return "SLEEP";
    case INST_STDOUT:
        return "STDOUT";
    case INST_STDIN:
        return "STDIN";
    case INST_MOV_IN:
        return "MOV_IN";
    case INST_MOV_OUT:
        return "MOV_OUT";
    case INST_COPY_MEM:
        return "COPY_MEM";
    case INST_MUTEX_CREATE:
        return "MUTEX_CREATE";
    case INST_MUTEX_LOCK:
        return "MUTEX_LOCK";
    case INST_MUTEX_UNLOCK:
        return "MUTEX_UNLOCK";
    case INST_MEM_ALLOC:
        return "MEM_ALLOC";
    case INST_MEM_FREE:
        return "MEM_FREE";
    case INST_INIT_PROC:
        return "INIT_PROC";
    default:
        return NULL;
    }
}