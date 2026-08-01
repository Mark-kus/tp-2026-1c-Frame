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

// Descripción de un stick tal como lo ve el CPU: su rango en el espacio físico global
// y el socket ya conectado contra él.
typedef struct
{
    int stick_id;           // índice del stick en el espacio de direcciones global
    int fd;                 // socket ya conectado y con handshake hecho
    uint32_t inicio_global; // dirección física global donde arranca este stick
    uint32_t tamano;        // bytes que ocupa este stick
} t_stick_info;

// Rango físico dentro de UN stick concreto (resultado parcial de una traducción).
typedef struct
{
    int stick_id;              // stick al que hay que enviar la operación
    int fd;                    // socket de ese stick, resuelto por la MMU
    uint32_t direccion_fisica; // offset LOCAL dentro del stick: es lo que espera su protocolo
    uint32_t direccion_global; // la misma posición en el espacio físico global, para loguear
    uint32_t tamano;           // bytes que caen en este stick
} t_rango_fisico;

/**
 * Callback que la MMU invoca cuando una dirección física válida cae fuera de todos los
 * sticks que conoce. Su trabajo es re-pedirle el layout a Kernel Memory, conectarse a
 * los sticks nuevos y llamar a mmu_actualizar_sticks().
 *
 * Devuelve true si el layout cambió (y por lo tanto vale la pena reintentar).
 *
 * Existe porque el layout se tomaba una única vez al arrancar la CPU: un Memory Stick
 * enchufado más tarde ampliaba el espacio físico global, Kernel Memory empezaba a
 * asignar ahí, y esta CPU leía esas direcciones como inexistentes y mataba al proceso
 * con un SEG_FAULT falso.
 */
typedef bool (*t_refresco_layout)(void);

void mmu_set_refresco_layout(t_refresco_layout refresco);

/**
 * Reemplaza el layout de sticks. La MMU se queda con `sticks_globales` y destruye el
 * anterior, así que los fds que se quieran conservar tienen que venir ya copiados en
 * la lista nueva (ver mmu_fd_de_stick()).
 */
void mmu_actualizar_sticks(t_list *sticks_globales);

/**
 * Devuelve el socket ya abierto contra `stick_id`, o -1 si la MMU no lo conoce.
 * Lo usa el refresco para no reconectarse a los sticks que ya tenía.
 */
int mmu_fd_de_stick(int stick_id);

/** Cuántos sticks conoce la MMU en este momento. */
int mmu_cantidad_sticks(void);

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
