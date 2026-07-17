#include "ciclo_de_instruccion.h"
#include "mmu.h"

static int es_syscall(t_instruccion tipo)
{
    switch (tipo)
    {
    case INST_EXIT:
    case INST_SLEEP:
    case INST_STDOUT:
    case INST_STDIN:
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

t_motivo_retorno ejecutar_ciclo(t_PCB *pcb, int fd_memory, int *fds_sticks, int cantidad_sticks, int fd_scheduler)
{
    (void)fds_sticks; // Se usarán en execute_memoria (MOV_IN/OUT, próxima iteración)
    (void)cantidad_sticks;
    while (1)
    {
        // FETCH
        char *instruccion_str = fetch(fd_memory, pcb->PID, pcb->registros.PC);
        if (instruccion_str == NULL)
        {
            log_error(logger, "## PID: %u - Error en FETCH, abortando ciclo", pcb->PID);
            return MOTIVO_ERROR;
        }

        // DECODE
        t_instruccion_decodificada instruccion = decode(instruccion_str);
        free(instruccion_str);

        uint32_t pc_antes = pcb->registros.PC;

        // SYSCALL (incluye EXIT: el Scheduler decide qué hacer según el nombre de la syscall)
        if (es_syscall(instruccion.tipo))
        {
            int resultado = procesar_syscall(instruccion, pcb, fd_memory, fd_scheduler);
            liberar_argumentos(instruccion.argumentos, instruccion.cantidad_argumentos);
            return (resultado == -1) ? MOTIVO_ERROR : MOTIVO_SYSCALL;
        }

        // TRANSLATE (MMU) — para instrucciones que acceden a memoria (MOV_IN, MOV_OUT)
        if (instruccion.requiere_traduccion)
        {
            t_resultado_traduccion trad = mmu_traducir(pcb, instruccion.dir_logica, instruccion.tamano_operacion);
            if (trad.status == MMU_SEG_FAULT)
            {
                log_error(logger, "## PID: %u - SEG_FAULT en dir_logica=%u", pcb->PID, instruccion.dir_logica);
                liberar_argumentos(instruccion.argumentos, instruccion.cantidad_argumentos);
                liberar_resultado_traduccion(&trad);
                return MOTIVO_SEG_FAULT;
            }
            // TODO próxima iteración: execute_memoria(instruccion, pcb, trad.rangos, fds_sticks)
            // consume los rangos y consolida lecturas/escrituras contra cada stick.
            liberar_resultado_traduccion(&trad);
            liberar_argumentos(instruccion.argumentos, instruccion.cantidad_argumentos);
            pcb->registros.PC++;
            continue;
        }

        // EXECUTE (instrucciones aritméticas / de control: SET, SUM, SUB, JNZ, NOOP)
        execute(instruccion, pcb);
        liberar_argumentos(instruccion.argumentos, instruccion.cantidad_argumentos);

        // Incrementar PC solo si EXECUTE no lo modificó (ej. JNZ puede saltar)
        if (pcb->registros.PC == pc_antes)
            pcb->registros.PC++;

        // CHECK INTERRUPT (fin de quantum)
        if (check_interrupt())
        {
            log_info(logger, "## PID: %u - Interrupcion detectada por quantum", pcb->PID);
            return MOTIVO_QUANTUM;
        }
    }
}
