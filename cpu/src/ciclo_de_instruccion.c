#include "ciclo_de_instruccion.h"
#include "fetch.h"
#include "decode.h"
#include "execute.h"
#include "main.h"
#include <stdlib.h>

static int es_syscall(t_instruccion tipo)
{
    switch (tipo) {
    case INST_SLEEP:
    case INST_STDOUT:
    case INST_STDIN:
    case INST_MOV_IN:
    case INST_MOV_OUT:
    case INST_COPY_MEM:
    case INST_MUTEX_CREATE:
    case INST_MUTEX_LOCK:
    case INST_MUTEX_UNLOCK:
    case INST_MEM_ALLOC:
    case INST_MEM_FREE:
    case INST_INIT_PROC:
        return 1;
    default:
        return 0;
    }
}

t_motivo_retorno ejecutar_ciclo(t_PCB *pcb, int fd_memory, int fd_stick)
{
    while (1) {
        // FETCH
        char *instruccion_str = fetch(fd_memory, pcb->PID, pcb->registros.PC);
        if (instruccion_str == NULL) {
            log_error(logger, "## PID: %u - Error en FETCH, abortando ciclo", pcb->PID);
            return MOTIVO_EXIT;
        }

        // DECODE
        t_instruccion_decodificada instruccion = decode(instruccion_str);
        free(instruccion_str);

        uint32_t pc_antes = pcb->registros.PC;

        // EXIT
        if (instruccion.tipo == INST_EXIT) {
            log_info(logger, "## PID: %u - EXECUTE - EXIT", pcb->PID);
            liberar_argumentos(instruccion.argumentos, instruccion.cantidad_argumentos);
            pcb->registros.PC++;
            return MOTIVO_EXIT;
        }

        // SYSCALL
        if (es_syscall(instruccion.tipo)) {
            // TODO: procesar cada syscall y enviar al modulo correspondiente
            log_info(logger, "## PID: %u - SYSCALL - tipo: %d", pcb->PID, instruccion.tipo);
            liberar_argumentos(instruccion.argumentos, instruccion.cantidad_argumentos);
            pcb->registros.PC++;
            return MOTIVO_SYSCALL;
        }

        // EXECUTE (instrucciones aritméticas / de control: SET, SUM, SUB, JNZ, NOOP)
        execute(instruccion, pcb);
        liberar_argumentos(instruccion.argumentos, instruccion.cantidad_argumentos);

        // Incrementar PC solo si EXECUTE no lo modificó (ej. JNZ puede saltar)
        if (pcb->registros.PC == pc_antes)
            pcb->registros.PC++;

        // CHECK INTERRUPT (fin de quantum)
        if (check_interrupt()) {
            log_info(logger, "## PID: %u - Interrupcion detectada por quantum", pcb->PID);
            return MOTIVO_QUANTUM;
        }
    }
}
