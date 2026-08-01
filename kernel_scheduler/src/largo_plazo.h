#ifndef LARGO_PLAZO_H_
#define LARGO_PLAZO_H_

#include "main.h"
#include "estado_procesos.h"
#include "km_cliente.h"
#include "mediano_plazo.h"
#include "mutex.h"
#include "pausa.h"
#include "structs.h"
#include <commons/log.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

/**
 * Descripcion: Crea un PCB nuevo (PID, prioridad original/heredada, path de
 * pseudocódigo) y lo registra en la lista de estado NUEVO.
 * @param pid PID del proceso a crear.
 * @param prioridad_original Prioridad inicial del proceso.
 * @param path_instrucciones Ruta al archivo de pseudocódigo del proceso.
 * @return PCB creado y registrado en NUEVO, o NULL si falló la reserva de memoria o el registro.
 */
t_PCB *crear_proceso(uint32_t pid, uint32_t prioridad_original, const char *path_instrucciones);

/**
 * Descripcion: Devuelve el proximo PID libre. Arranca en 1: el 0 es el proceso inicial.
 * @return Siguiente PID disponible.
 */
uint32_t siguiente_pid(void);

/**
 * Descripcion: Ingresa un proceso desde NUEVO a LISTO, moviéndolo a la cola de LISTO.
 * @param pcb Proceso a pasar de NUEVO a LISTO.
 * @return No retorna valor (void).
 */
void pasar_nuevo_a_listo(t_PCB *pcb);

/**
 * Descripcion: Le pide a Kernel Memory que registre el proceso (con su pseudocodigo) y, si acepta,
 * lo pasa de NUEVO a LISTO. Si KM lo rechaza el proceso pasa a TERMINADO sin haber ejecutado.
 * @param pcb Proceso a admitir.
 * @return true si el proceso quedo en LISTO, false si Kernel Memory lo rechazó.
 */
bool admitir_proceso(t_PCB *pcb);

/**
 * Descripcion: Punto unico de finalizacion: cancela el timer de suspension, pasa el proceso a
 * TERMINADO, loguea el motivo obligatorio, libera los mutex que tenía tomados
 * (desbloqueando a los procesos habilitados) y le pide a Kernel Memory que libere
 * todo lo que ocupaba.
 * @param pcb Proceso a finalizar.
 * @param motivo Texto del log obligatorio ("EXIT", "SEG_FAULT", "ERROR_CPU", "BSOD", "OUT_OF_MEMORY").
 * @return No retorna valor (void).
 */
void finalizar_proceso(t_PCB *pcb, const char *motivo);

/**
 * Descripcion: Pantallazo azul: Kernel Memory avisó que la memoria se corrompió (se cayó un stick).
 * Pausa la planificación, interrumpe todas las CPUs y finaliza TODOS los procesos
 * (de cualquier estado activo) con motivo BSOD, y termina el módulo con exit(). No
 * le avisa a Kernel Memory de las finalizaciones: la memoria ya no es confiable.
 * @param fd_stick_caido fd del stick que se cayó, sólo para el log.
 * @return No retorna: el proceso termina con exit(EXIT_FAILURE).
 */
void manejar_bsod(uint32_t fd_stick_caido);

#endif
