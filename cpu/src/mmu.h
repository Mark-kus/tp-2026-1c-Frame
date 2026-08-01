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

/**
 * Descripcion: Registra el callback que la MMU invocará cuando una dirección física
 * válida caiga fuera de todos los sticks conocidos, para poder re-pedir el layout a
 * Kernel Memory.
 * @param refresco Función callback de refresco de layout (o NULL para desactivarlo).
 * @return No retorna valor (void).
 */
void mmu_set_refresco_layout(t_refresco_layout refresco);

/**
 * Descripcion: Reemplaza el layout de sticks. La MMU se queda con sticks_globales y
 * destruye el anterior, así que los fds que se quieran conservar tienen que venir ya
 * copiados en la lista nueva (ver mmu_fd_de_stick()).
 * @param sticks_globales Nueva lista de t_stick_info* con la disposición global de sticks (la MMU toma ownership).
 * @return No retorna valor (void).
 */
void mmu_actualizar_sticks(t_list *sticks_globales);

/**
 * Descripcion: Devuelve el socket ya abierto contra stick_id, o -1 si la MMU no lo
 * conoce. Lo usa el refresco para no reconectarse a los sticks que ya tenía.
 * @param stick_id Identificador del stick buscado.
 * @return Socket (fd) conectado a ese stick, o -1 si no está en la lista actual de sticks.
 */
int mmu_fd_de_stick(int stick_id);

/**
 * Descripcion: Cuántos sticks conoce la MMU en este momento.
 * @return Cantidad de sticks en la lista actual (0 si no hay ninguna cargada).
 */
int mmu_cantidad_sticks(void);

typedef struct
{
    t_mmu_status status;
    t_list *rangos; // lista de t_rango_fisico (>= 1 si OK, NULL si SEG_FAULT)
} t_resultado_traduccion;

/**
 * Descripcion: Inicializa la MMU con la disposición global de los sticks y el tamaño
 * máximo de segmento. Debe llamarse una vez al arranque del CPU.
 * @param sticks_globales Lista de t_stick_info* con la disposición global de sticks (la MMU toma ownership).
 * @param tam_max_segmento Tamaño máximo (en bytes) de un segmento, usado para calcular número de segmento y desplazamiento.
 * @return No retorna valor (void).
 */
void mmu_init(t_list *sticks_globales, uint32_t tam_max_segmento);

/**
 * Descripcion: Traduce una dirección lógica de un proceso a una lista de rangos físicos
 * (uno por cada stick involucrado). Calcula el número de segmento y el desplazamiento
 * a partir de dir_logica y el tamaño máximo de segmento, valida que el segmento exista
 * en la tabla de segmentos del PCB y que el acceso no se salga de él; si la dirección
 * física resultante cae fuera del layout conocido, intenta refrescarlo mediante el
 * callback registrado con mmu_set_refresco_layout().
 * @param pcb Bloque de control del proceso, con su tabla de segmentos.
 * @param dir_logica Dirección lógica a traducir.
 * @param tamano_bytes Cantidad de bytes que se van a leer/escribir a partir de esa dirección.
 * @return Estructura t_resultado_traduccion con status MMU_OK y la lista de rangos
 * físicos si la traducción fue exitosa, o status MMU_SEG_FAULT y rangos en NULL si el
 * segmento no existe, el acceso excede el segmento, o alguna dirección física cae fuera
 * de todos los sticks conocidos.
 */
t_resultado_traduccion mmu_traducir(t_PCB *pcb, uint32_t dir_logica, uint32_t tamano_bytes);

/**
 * Descripcion: Libera la lista de rangos físicos de un resultado de traducción
 * (no libera el struct t_resultado_traduccion en sí, sólo su lista interna).
 * @param r Resultado de traducción cuya lista de rangos se libera.
 * @return No retorna valor (void).
 */
void liberar_resultado_traduccion(t_resultado_traduccion *r);

/**
 * Descripcion: Libera la información global de sticks: cierra el socket de cada stick
 * conocido y destruye la lista, y limpia el callback de refresco de layout y el tamaño
 * máximo de segmento. Llamar en el shutdown del CPU.
 * @return No retorna valor (void).
 */
void mmu_destroy(void);

#endif
