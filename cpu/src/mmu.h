#ifndef MMU_H_
#define MMU_H_

#include <stdint.h>
#include <stdbool.h>
#include <commons/collections/list.h>
#include <commons/log.h>
#include <structs.h>

extern t_log *logger;

typedef enum
{
    MMU_OK,
    MMU_SEG_FAULT,
} t_mmu_status;

// Descripción de un stick tal como lo ve el CPU: su rango en el espacio físico global.
typedef struct
{
    int stick_id;           // índice en el array fds_sticks del CPU
    uint32_t inicio_global; // dirección física global donde arranca este stick
    uint32_t tamano;        // bytes que ocupa este stick
} t_stick_info;

// Rango físico dentro de UN stick concreto (resultado parcial de una traducción).
typedef struct
{
    int stick_id;              // stick al que hay que enviar la operación
    uint32_t direccion_fisica; // offset local dentro del stick
    uint32_t tamano;           // bytes que caen en este stick
} t_rango_fisico;

typedef struct
{
    t_mmu_status status;
    t_list *rangos; // lista de t_rango_fisico (>= 1 si OK, NULL si SEG_FAULT)
} t_resultado_traduccion;

/**
 * Inicializa la MMU con la disposición global de los sticks y el tamaño de segmento.
 * Debe llamarse una vez al arranque del CPU.
 * sticks_globales: lista de t_stick_info* (la MMU toma ownership).
 */
void mmu_init(t_list *sticks_globales, uint32_t tam_max_segmento);

/**
 * Traduce una dirección lógica a una lista de rangos físicos (uno por stick involucrado).
 * Devuelve MMU_SEG_FAULT si:
 *   - num_segmento >= cantidad de segmentos del PCB
 *   - desplazamiento + tamano_bytes se sale del segmento
 */
t_resultado_traduccion mmu_traducir(t_PCB *pcb, uint32_t dir_logica, uint32_t tamano_bytes);

/**
 * Libera la lista de rangos de un resultado (no libera el struct en sí).
 */
void liberar_resultado_traduccion(t_resultado_traduccion *r);

/**
 * Libera la información global de sticks. Llamar en el shutdown del CPU.
 */
void mmu_destroy(void);

#endif
