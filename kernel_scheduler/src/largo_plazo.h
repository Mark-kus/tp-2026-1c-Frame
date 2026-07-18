#ifndef LARGO_PLAZO_H_
#define LARGO_PLAZO_H_

// Incluir aquí todas las dependencias que usa el módulo
#include "main.h"
#include "estado_procesos.h"
#include "km_cliente.h"
#include "structs.h"
#include <commons/log.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

// Crea un proceso y lo registra en NEW
t_PCB *crear_proceso(uint32_t pid, uint32_t prioridad_original, const char *path_instrucciones);

// Ingresa un proceso desde NEW a READY y lo agrega a la cola de READY
void pasar_nuevo_a_listo(t_PCB *pcb);

/**
 * Le pide a Kernel Memory que registre el proceso (con su pseudocodigo) y, si acepta,
 * lo pasa de NEW a READY. Si KM lo rechaza el proceso termina sin haber ejecutado.
 * Devuelve true si el proceso quedo en READY.
 */
bool admitir_proceso(t_PCB *pcb);

/**
 * Punto unico de finalizacion: cancela el timer de suspension, pasa el proceso a
 * TERMINADO, loguea el motivo obligatorio y le pide a Kernel Memory que libere
 * todo lo que ocupaba.
 *
 * @param pcb Proceso a finalizar.
 * @param motivo Texto del log obligatorio ("EXIT", "SEG_FAULT", "ERROR_CPU", "BSOD").
 */
void finalizar_proceso(t_PCB *pcb, const char *motivo);

#endif // LARGO_PLAZO_H_
