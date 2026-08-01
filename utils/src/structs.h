#ifndef STRUCTS_H_
#define STRUCTS_H_

#include <commons/collections/queue.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// ============================================================================
// ENUMERACIONES
// ============================================================================

/**
 * Estados posibles de un proceso
 */
typedef enum
{
    NUEVO,
    LISTO,
    EJECUTANDO,
    BLOQUEADO,
    SUSPENDIDO_LISTO,
    SUSPENDIDO_BLOQUEADO,
    TERMINADO
} t_estado_proceso;

// ============================================================================
// STRUCTS
// ============================================================================

/**
 * Estructura que representa los registros de la CPU
 * Basada en la arquitectura x86/x64
 */
typedef struct
{
    uint8_t AX;   // Registro Numérico de propósito general (1 byte)
    uint8_t BX;   // Registro Numérico de propósito general (1 byte)
    uint8_t CX;   // Registro Numérico de propósito general (1 byte)
    uint8_t DX;   // Registro Numérico de propósito general (1 byte)
    uint32_t EAX; // Registro Numérico de propósito general (4 bytes)
    uint32_t EBX; // Registro Numérico de propósito general (4 bytes)
    uint32_t ECX; // Registro Numérico de propósito general (4 bytes)
    uint32_t EDX; // Registro Numérico de propósito general (4 bytes)
    uint32_t SI;  // Contiene la dirección lógica de memoria de origen (4 bytes)
    uint32_t DI;  // Contiene la dirección lógica de memoria de destino (4 bytes)
    uint32_t PC;  // Program Counter, indica la próxima instrucción a ejecutar (4 bytes)
} t_registros;

// TODO: Chequear corroboracion cuando terminado el KMemory
/**
 * Entrada de la tabla de segmentos de un proceso
 */
typedef struct
{
    int pid;
    int id_segmento;
    int base;
    int tamanio;
} t_segmento;

/**
 * Tabla de segmentos de un proceso, tal como viaja en el contexto de ejecucion.
 *
 * OJO: `entradas` es un ARRAY PLANO de `cantidad` elementos, no una t_list. Antes el
 * campo estaba declarado t_list* pero la CPU le asignaba un malloc() crudo y despues
 * lo leia con list_get(): compilaba (list_get toma void*) y era undefined behavior.
 *
 * Ademas la posicion en el array NO es el numero de segmento: aca vienen solo los
 * segmentos VIVOS del proceso, asi que despues de un MEM_FREE los id_segmento quedan
 * con huecos. Para traducir hay que buscar por id_segmento, nunca indexar por posicion.
 */
typedef struct
{
    t_segmento *entradas; // Array plano de `cantidad` entradas (formato de red)
    uint32_t cantidad;    // Cantidad de segmentos vivos
} t_tabla_segmentos;

/**
 * Estructura que representa un Process Control Block (PCB)
 * Contiene toda la información de un proceso
 */
typedef struct
{
    uint32_t PID;                      // Process ID (autoincremental, comienza en 0)
    uint32_t prioridad_heredada;       // Prioridad heredada del proceso
    uint32_t prioridad_original;       // Prioridad original del proceso
    t_estado_proceso estado;           // Estado actual del proceso
    t_registros registros;             // Registros de la CPU del proceso
    char *path_instrucciones;          // Path del archivo de instrucciones
    t_tabla_segmentos tabla_segmentos; // Tabla de segmentos (solo poblada en CPU)
} t_PCB;

/**
 * Descripcion: Convierte un estado de proceso (t_estado_proceso) a su nombre legible
 * abreviado, usado para mostrarlo en los logs (ej: LISTO -> "READY").
 * @param estado Estado del proceso a convertir.
 * @return Cadena constante con el nombre legible del estado, o "DESCONOCIDO" si el valor no es un estado válido.
 */
const char *estado_to_string(t_estado_proceso estado);

/**
 * Estructura que representa un MUTEX
 * Usado para sincronización entre procesos
 */
typedef struct
{
    char *nombre;                 // Nombre identificador del mutex
    int estado;                   // Estado del mutex (1 = libre, 0 = ocupado)
    t_queue *procesos_bloqueados; // Cola de procesos bloqueados esperando el mutex
    void *duenio_actual;          // t_PCB* del proceso que lo tiene tomado (NULL si libre). Se usa para la herencia de prioridades.
} t_mutex;

/**
 * Códigos de operación (mensajes entre módulos)
 */
typedef enum
{
    OP_OK,
    OP_ERROR,
    // CPU <-> SCHEDULER
    OP_DESPACHAR_PROCESO,  // Scheduler -> CPU: envía PID a ejecutar
    OP_FIN_QUANTUM,        // CPU -> Scheduler: devuelve contexto por fin de quantum
    OP_SYSCALL,            // CPU -> Scheduler: devuelve contexto por syscall
    OP_PROCESO_FINALIZADO, // CPU -> Scheduler: proceso terminó (EXIT)
    OP_INTERRUPCION,       // Scheduler -> CPU: interrumpir proceso actual

    // CPU <-> KERNEL MEMORY
    OP_SOLICITAR_CONTEXTO,    // CPU -> KM: pide contexto de ejecución por PID
    OP_GUARDAR_CONTEXTO,      // CPU -> KM: guarda contexto actualizado
    OP_FETCH_INSTRUCCION,     // CPU -> KM: pide instrucción [PID, PC]
    OP_RESPUESTA_INSTRUCCION, // KM -> CPU: responde con string de instrucción
    OP_PSEUDOCODE_READ,
    OP_MEMORY_LAYOUT_REQUEST, // CPU -> KM: pide TAM_MAX_SEGMENTO + sizes de sticks registrados
    OP_AGREGAR_STICK,

    // MEMORY STICKS
    OP_MEMORY_READ,
    OP_MEMORY_WRITE,

    // SCHEDULLER
    CPU_RUNING,
    CPU_FINISH,
    EXECUTE_PROCESS,
    CHECK_INTERRUPT,
    OP_INFORMAR_TAMANIO,
    OP_INFORMAR_CORRUPCION,
    OP_INFORMAR_COMPACTACION,
    OP_CREAR_SEGMENTO,
    OP_ELIMINAR_SEGMENTO,
    // SWAP
    OP_SWAP_INFO,                // swap informa a KM tamaño total y tamaño de bloque
    OP_SWAP_LEER_BLOQUE,         // KM a swap pide leer un bloque
    OP_SWAP_ESCRIBIR_BLOQUE,     // KM a swap pide escribir un bloque
    OP_SWAP_RESPUESTA_LECTURA,   // swap a KM contenido leído (o status -1 si error)
    OP_SWAP_RESPUESTA_ESCRITURA, // swap a KM status de la escritura

    // IO
    OP_STDIN_REQUEST,
    OP_STDIN_RESPONSE,
    OP_STDOUT_REQUEST,
    OP_STDOUT_END,
    OP_SLEEP_REQUEST,
    OP_SLEEP_END,

    // ---------------------------------------------------------------------------
    // Se agregan siempre AL FINAL: los valores del enum viajan por socket, y meter
    // uno en el medio correria la numeracion de todos los que le siguen, rompiendo
    // la compatibilidad con cualquier modulo que no se haya recompilado.
    // ---------------------------------------------------------------------------

    // SCHEDULER -> KERNEL MEMORY (ciclo de vida del proceso)
    OP_CREAR_PROCESO,      // [PID][prioridad][largo_path][path] -> OP_OK / OP_ERROR
    OP_FINALIZAR_PROCESO,  // [PID] -> OP_OK
    OP_SUSPENDER_PROCESO,  // [PID] -> OP_OK [bytes_liberados] / OP_ERROR
    OP_DESUSPENDER_PROCESO, // [PID] -> OP_OK / OP_ERROR (no entra en memoria)
    OP_CONSULTAR_ESPACIO,  // [PID] -> OP_OK [entra_sin_compactar][bytes_req][mayor_hueco]

    // CPU -> SCHEDULER
    OP_IDENTIFICAR_CPU     // [largo_id][id]: aparea el socket de dispatch con el de interrupciones
} op_code;

/**
 * Códigos de rol (identificación entre módulos)
 */
typedef enum
{
    ROLE_CPU,
    ROLE_CPU_INTERRUPT,
    ROLE_KERNEL_MEMORY,
    ROLE_MEMORY_STICK,
    ROLE_KERNEL_SCHEDULER,
    ROLE_SWAP,
    ROLE_IO_STDIN,
    ROLE_IO_STDOUT,
    ROLE_IO_SLEEP,

    // Se agrega AL FINAL por el mismo motivo que los op_codes: el rol viaja por el
    // handshake, y meterlo en el medio correria la numeracion de los que le siguen.
    //
    // Segunda conexion del Scheduler contra Kernel Memory, dedicada a los avisos que KM
    // manda por iniciativa propia (tamaño de memoria, corrupcion). Tenerlos en su propia
    // conexion evita que un aviso se cuele como respuesta a un pedido.
    ROLE_KERNEL_SCHEDULER_EVENTOS,
} role_code;

/**
 * Estructura basica de un buffer
 */
typedef struct
{
    uint32_t size; // Tamaño del payload
    void *stream;  // Payload
} t_buffer;

/**
 * Estructura basica de un paquete a enviar por socket
 */
typedef struct
{
    op_code codigo_operacion;
    t_buffer *buffer;
} t_paquete;

#endif // STRUCTS_H_
