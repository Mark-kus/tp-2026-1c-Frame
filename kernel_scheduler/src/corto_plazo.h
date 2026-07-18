#ifndef CORTO_PLAZO_H_
#define CORTO_PLAZO_H_

//Commons
#include <commons/log.h>
#include <commons/string.h>
#include <commons/config.h>

//Librerias de C
#include <pthread.h>
#include <stdbool.h>
#include <pthread.h>

//Funciones propias
#include "structs.h"
#include "mensajes.h"
#include "funciones.h"
#include "estado_procesos.h"

/* =========================
STRUCTS
========================= */
// Algoritmos de planificación disponibles ----------------------
typedef enum{
    FIFO,
    RR,
    CMN,
} t_algoritmo_planificacion;

// Configuraciónes de colas -------------------------------------
typedef struct {
} config_cola_FIFO;

typedef struct {
    int quantum;
} config_cola_RR;

typedef struct {
    int quantum;
    int fd_conexion_cpu;
    t_PCB* proceso_ejecutando;
} t_interruption;

typedef struct {
    int* quantums_por_nivel;
    bool desalojo_habilitado;
    int cantidad_niveles_prioridad;
    t_algoritmo_planificacion* algoritmos_por_nivel;
} config_tabla_CMN;

// Planificador global ------------------------------------------------------
typedef struct {
    t_algoritmo_planificacion algoritmo_actual;

    union {
        config_cola_FIFO fifo;
        config_cola_RR rr;
        config_tabla_CMN cmn;
    } configuracion_algoritmo;

} t_planificador;

// Estructura para contextos de cada CPU ------------------------------------------------------
typedef struct {
    int fd;
    char* id; // Identificador que la CPU manda por OP_IDENTIFICAR_CPU (argv), para logs
    bool libre;

    pthread_mutex_t mutex;

    t_PCB* pcb;

} t_cpu_context;

/* =========================
VARIABLES EXTERNAS
========================= */

extern t_log* logger;
extern t_list* listado_cpus;
extern t_planificador* planificador;

/* =========================
FUNCIONES
========================= */

/**
 * Descripción: Inicializa el planificador según el algoritmo configurado
 * en el archivo de configuración.
 *
 * @param config Configuración del sistema.
 * @return Estructura de planificador inicializada.
 */
t_planificador inicializar_planificador(t_config *config);

/**
 * Descripción: Inicializa un planificador FIFO.
 *
 * @param config Configuración del sistema 
 * @return Estructura de planificador configurada para FIFO.
 */
t_planificador inicializar_fifo(t_config *config);

/**
 * Descripción: Inicializa un planificador Round Robin leyendo
 * el quantum desde la configuración.
 *
 * @param config Configuración del sistema.
 * @return Estructura de planificador configurada para RR.
 */
t_planificador inicializar_rr(t_config *config);

/**
 * Descripción: Inicializa un planificador CMN (Colas Multinivel),
 * cargando algoritmos, quantums y configuración de desalojo para
 * cada nivel de prioridad.
 *
 * @param config Configuración del sistema.
 * @return Estructura de planificador configurada para CMN.
 */
t_planificador inicializar_cmn(t_config *config);

/**
 * Descripción: Desaloja (si corresponde segun el algoritmo activo) al proceso de EJECUTANDO con
 * peor prioridad que pcb_entrante. No hace nada si el algoritmo no es CMN o si el
 * desalojo entre colas esta deshabilitado por configuracion.
 *
 * @param pcb_entrante Proceso que solicita ingresar a ejecución.
 * @return void
 */
void desalojar_proceso(t_PCB *pcb_entrante);

/**
 * Descripción: Corre desalojar_proceso() en un hilo aparte para no bloquear al caller (que puede
 * ser, p. ej., el hilo de un timer de mediano plazo) con el round-trip de red que
 * implica interrumpir a la CPU que este ejecutando al proceso desalojado.
 *
 * @param pcb_entrante Proceso que acaba de ingresar a una cola lista.
 * @return void
 */
void lanzar_chequeo_desalojo_cmn(t_PCB *pcb_entrante);

/**
 * Descripción: Envía una interrupción a la CPU que está ejecutando
 * el proceso indicado para detener su ejecución.
 * TODO: Implementar el envio de la interrupcion CHECK_INTERRUPT a la CPU fisica que
 * esta ejecutando a `victima`, para que dicha CPU deje de correr sus instrucciones.
 * Pasos que debe hacer esta funcion:
 *   1. Buscar en listado_cpus el t_cpu_context cuyo cpu->pcb->PID == victima->PID.
 *   2. Si no se encuentra (la CPU ya libero/termino el proceso por otra via), retornar.
 *   3. Enviar el paquete CHECK_INTERRUPT a esa CPU y esperar su confirmacion (sin
 *      volver a llamar cambiar_estado sobre `victima`, porque desalojar_proceso() ya
 *      la movio a LISTO).
 *   4. Al recibir la confirmacion, liberar la CPU (liberar_cpu()) para que vuelva a
 *      quedar disponible para el proximo despacho.
 *
 * @param victima Proceso que debe ser interrumpido.
 * @return void
 */
void interrumpir_proceso_en_cpu(t_PCB *victima);

/**
 * Descripción: Ejecuta el algoritmo FIFO enviando el próximo
 * proceso listo a una CPU.
 *
 * @param fd_conexion_cpu Socket conectado a la CPU.
 * @return void
 */
void ejecutar_fifo(int fd_conexion_cpu);

/**
 * Descripción: Ejecuta el algoritmo Round Robin enviando un proceso
 * a CPU y programando la interrupción al vencer el quantum a travez de un hilo.
 *
 * @param fd_conexion_cpu Socket conectado a la CPU.
 * @return void
 */
void ejecutar_rr(int fd_conexion_cpu);

/**
 * Descripción: Ejecuta el algoritmo CMN enviando el próximo proceso
 * listo a CPU y aplicando la política definida para su nivel.
 *
 * @param fd_conexion_cpu Socket conectado a la CPU.
 * @return void
 */
void ejecutar_cmn(int fd_conexion_cpu);

/**
 * Descripción: Convierte una representación textual de un algoritmo
 * de planificación a su valor enumerado correspondiente.
 *
 * @param string Nombre del algoritmo ("FIFO", "RR" o "CMN").
 * @return Algoritmo de planificación correspondiente.
 */
t_algoritmo_planificacion convertir_string_a_algoritmo(char* string);

/**
 * Descripción: Compara dos procesos según su prioridad heredada.
 *
 * @param a Primer PCB a comparar.
 * @param b Segundo PCB a comparar.
 * @return true si el primer PCB tiene prioridad menor o igual al segundo.
 * @return false en caso contrario.
 */
bool comparar_prioridad(void* a, void* b);

/**
 * Descripción: Busca el proceso en ejecución con peor
 * prioridad de todos y peor que el proceso entrante.
 *
 * @param pcb_entrante Proceso que podría provocar un desalojo.
 * @return PCB encontrado o NULL si no existe uno con peor prioridad.
 */
t_PCB *proceso_de_menor_prioridad(t_PCB *pcb_entrante);

/**
 * Descripción: Envía un proceso a una CPU para comenzar su ejecución
 * y actualiza su estado a EJECUTANDO cuando la CPU lo confirma.
 *
 * @param fd_conexion_cpu Socket conectado a la CPU.
 * @param pcb Proceso a ejecutar.
 * @return void
 */
void enviar_proceso_a_ejecutar(int fd_conexion_cpu, t_PCB *pcb);

/**
 * Descripción: Envía una interrupción a la CPU para desalojar el
 * proceso indicado y devolverlo al estado LISTO.
 *
 * @param fd_conexion_cpu Socket conectado a la CPU.
 * @param pcb Proceso a interrumpir.
 * @return void
 */
void enviar_interupcion_a_proceso(int fd_conexion_cpu, t_PCB *pcb);

/**
 * Descripción: Espera el tiempo correspondiente al quantum y,
 * si el proceso sigue ejecutándose, envía una interrupción.
 *
 * @param arg Puntero a una estructura t_interruption.
 * @return NULL.
 */
void* esperar_quantum(void* arg);

/**
 * Descripción: Busca una CPU libre dentro del listado de CPUs
 * registradas y la reserva para su uso.
 *
 * @return Contexto de CPU libre o NULL si no hay CPUs disponibles.
 */
t_cpu_context* buscar_cpu_libre();

/**
 * Descripción: Libera una CPU, marcándola como disponible y
 * desvinculándola del proceso que estaba ejecutando.
 *
 * @param cpu CPU a liberar.
 * @return void
 */
void liberar_cpu(t_cpu_context* cpu);

/**
 * Descripción: Hilo encargado de escuchar mensajes provenientes
 * de una CPU y actualizar el estado de los procesos asociados.
 *
 * @param arg Puntero a un t_cpu_context.
 * @return NULL.
 */
void* loop_escuchar_cpu(void* arg);

/**
 * Descripción: Hilo principal del planificador. Busca CPUs libres,
 * selecciona procesos listos y los despacha para ejecución.
 *
 * @param arg Argumento no utilizado.
 * @return NULL.
 */
void* loop_planificador(void* arg);

/**
 * Descripción: Inicializa la estructura global utilizada para
 * almacenar los contextos de CPUs registradas.
 *
 * @return void
 */
void iniciar_cpus();

/**
 * Descripción: Registra una CPU recién conectada (el handshake de rol y el
 * identificador ya fueron resueltos por el caller): crea su t_cpu_context,
 * la agrega a listado_cpus y arranca su hilo de escucha (loop_escuchar_cpu).
 *
 * @param fd Socket ya conectado y con el handshake de rol resuelto.
 * @param id_cpu Identificador que mandó la CPU por OP_IDENTIFICAR_CPU. Esta
 *               función toma ownership del puntero (no liberarlo antes de llamarla).
 * @return void
 */
void agregar_cpu(int fd, char* id_cpu);

#endif