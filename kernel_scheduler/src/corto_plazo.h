#ifndef CORTO_PLAZO_H_
#define CORTO_PLAZO_H_

// Commons
#include <commons/log.h>
#include <commons/string.h>
#include <commons/config.h>

// Librerias de C
#include <pthread.h>
#include <stdbool.h>

// Funciones propias
#include "structs.h"
#include "mensajes.h"
#include "funciones.h"
#include "estado_procesos.h"

/* =========================
STRUCTS
========================= */
// Algoritmos de planificación disponibles ----------------------
typedef enum
{
    FIFO,
    RR,
    CMN,
} t_algoritmo_planificacion;

// Configuraciónes de colas -------------------------------------
typedef struct
{
} config_cola_FIFO;

typedef struct
{
    int quantum;
} config_cola_RR;

// Motivo por el que se le mandó una interrupción a una CPU. Se guarda en el
// t_cpu_context para saber, cuando la CPU devuelve el proceso, a qué cola va.
typedef enum
{
    INT_NINGUNA,
    INT_QUANTUM,
    INT_PRIORIDAD,
    INT_COMPACTACION,
} t_motivo_interrupcion;

// Estado de una CPU física. Reemplaza al viejo `bool libre` porque hay un tercer
// estado que importa: la CPU que está esperando la respuesta de una syscall no
// está ejecutando instrucciones, pero tampoco está disponible.
typedef enum
{
    CPU_LIBRE,
    CPU_EJECUTANDO,
    CPU_EN_SYSCALL,
} t_estado_cpu;

// Estructura para contextos de cada CPU ------------------------------------------------------
// Tiene DOS sockets (despacho e interrupciones) porque son conexiones distintas: la CPU
// manda su instrucción actual por una y recibe interrupciones (fin de quantum,
// desalojo por prioridad, compactación) por la otra. Ver activar_cpu_si_esta_completa().
typedef struct
{
    int fd_dispatch;
    int fd_interrupt;
    char *id_cpu; // Identificador que la CPU manda por OP_IDENTIFICAR_CPU (argv), para logs

    t_estado_cpu estado;
    t_PCB *pcb;

    // Contexto del desalojo en curso, si hay uno: se fija ANTES de mandar la
    // interrupción y se consume cuando loop_escuchar_cpu recibe el CHECK_INTERRUPT
    // de vuelta (que llega de forma asíncrona, no como respuesta directa).
    bool desalojo_pendiente;
    t_motivo_interrupcion motivo_interrupcion;

    pthread_mutex_t mutex;
} t_cpu_context;

// Contexto del hilo que espera el vencimiento de un quantum.
typedef struct
{
    int quantum;
    t_cpu_context *cpu;
    uint32_t pid; // se valida al vencer el quantum: si la CPU ya está con otro
                  // proceso, el timer se descarta solo
} t_interruption;

typedef struct
{
    int *quantums_por_nivel;
    bool desalojo_habilitado;
    int cantidad_niveles_prioridad;
    t_algoritmo_planificacion *algoritmos_por_nivel;
} config_tabla_CMN;

// Planificador global ------------------------------------------------------
typedef struct
{
    t_algoritmo_planificacion algoritmo_actual;

    union
    {
        config_cola_FIFO fifo;
        config_cola_RR rr;
        config_tabla_CMN cmn;
    } configuracion_algoritmo;

} t_planificador;

/* =========================
VARIABLES EXTERNAS
========================= */

extern t_log *logger;
extern t_list *listado_cpus;
extern t_planificador *planificador;

/* =========================
FUNCIONES
========================= */

/**
 * Descripcion: Lee PLANIFICATION_ALGORITHM del archivo de configuración y despacha
 * a inicializar_fifo(), inicializar_rr() o inicializar_cmn() según corresponda.
 * Aborta el proceso si el algoritmo no es reconocido.
 * @param config Configuración del sistema ya cargada.
 * @return Estructura de planificador inicializada según el algoritmo configurado.
 */
t_planificador inicializar_planificador(t_config *config);

/**
 * Descripcion: Arma un t_planificador con algoritmo FIFO, sin parámetros
 * adicionales que leer del config.
 * @param config Configuración del sistema (no se utiliza para FIFO).
 * @return Estructura de planificador con algoritmo_actual = FIFO.
 */
t_planificador inicializar_fifo(t_config *config);

/**
 * Descripcion: Arma un t_planificador con algoritmo Round Robin, leyendo el
 * quantum desde RR_QUANTUM del archivo de configuración.
 * @param config Configuración del sistema, de donde se lee RR_QUANTUM.
 * @return Estructura de planificador con algoritmo_actual = RR y su quantum configurado.
 */
t_planificador inicializar_rr(t_config *config);

/**
 * Descripcion: Arma un t_planificador con algoritmo Colas Multinivel (CMN),
 * leyendo de la configuración la cantidad de niveles, el algoritmo de cada
 * nivel (QUEUES_ALGORITHMS), si el desalojo entre colas está habilitado
 * (QUEUE_PREEMPTION) y el quantum a usar en los niveles RR (RR_QUANTUM).
 * @param config Configuración del sistema, de donde se leen los parámetros de CMN.
 * @return Estructura de planificador con algoritmo_actual = CMN y su tabla de niveles inicializada.
 */
t_planificador inicializar_cmn(t_config *config);

/**
 * Descripcion: Desaloja (si corresponde según el algoritmo activo) al proceso de EJECUTANDO con
 * peor prioridad que pcb_entrante. No hace nada si el algoritmo no es CMN o si el
 * desalojo entre colas está deshabilitado por configuración.
 * @param pcb_entrante Proceso que solicita ingresar a ejecución.
 * @return No retorna valor (void).
 */
void desalojar_proceso(t_PCB *pcb_entrante);

/**
 * Descripcion: Corre desalojar_proceso() en un hilo aparte para no bloquear al caller (que puede
 * ser, p. ej., el hilo de un timer de mediano plazo) con el round-trip de red que
 * implica interrumpir a la CPU que esté ejecutando al proceso desalojado.
 * @param pcb_entrante Proceso que acaba de ingresar a una cola lista.
 * @return No retorna valor (void).
 */
void lanzar_chequeo_desalojo_cmn(t_PCB *pcb_entrante);

/**
 * Descripcion: Busca en listado_cpus la CPU que tiene ejecutando a `victima` y le marca
 * el desalojo pendiente (motivo incluido) antes de mandarle la interrupción por su
 * canal separado. No cambia el estado del proceso: eso lo hace loop_escuchar_cpu
 * cuando la CPU confirma el desalojo de forma asíncrona.
 * @param victima Proceso que debe ser interrumpido.
 * @param motivo Por qué se lo desaloja (define a qué cola vuelve).
 * @return No retorna valor (void).
 */
void interrumpir_proceso_en_cpu(t_PCB *victima, t_motivo_interrupcion motivo);

/**
 * Descripcion: Interrumpe TODAS las CPUs que estén ejecutando instrucciones en este
 * momento (no las que están en CPU_EN_SYSCALL, que no tocan memoria de sticks). Se usa
 * para la compactación: no marca nada en LISTO, sólo dispara la interrupción; el
 * llamador espera las confirmaciones con esperar_desalojos() (ver pausa.h).
 * @return Cuántas CPUs quedaron con desalojo pendiente.
 */
int interrumpir_todas_las_cpus(void);

/**
 * Descripcion: Bajo CMN con desalojo habilitado, dice si hay algún proceso en READY
 * más prioritario que `pcb`, o sea si `pcb` no debería seguir ocupando la CPU.
 *
 * Existe porque interrumpir_proceso_en_cpu() sólo alcanza a las CPUs que están
 * ejecutando: si el desalojo se decide mientras la CPU está atendiendo una syscall
 * de ese mismo proceso, la interrupción no encuentra a quién ir y se pierde. Antes
 * de redespachar se vuelve a mirar la prioridad, que no depende de ninguna carrera.
 * @param pcb Proceso que está por volver a la CPU.
 * @return true si debe ceder la CPU en vez de seguir ejecutando.
 */
bool debe_ceder_por_prioridad(t_PCB *pcb);

/**
 * Descripcion: Convierte una representación textual de un algoritmo
 * de planificación a su valor enumerado correspondiente. Aborta el proceso si
 * la cadena no coincide con ninguno de los algoritmos soportados.
 * @param string Nombre del algoritmo ("FIFO", "RR" o "CMN").
 * @return Algoritmo de planificación correspondiente.
 */
t_algoritmo_planificacion convertir_string_a_algoritmo(char *string);

/**
 * Descripcion: Compara dos procesos según su prioridad heredada.
 * @param a Primer PCB a comparar.
 * @param b Segundo PCB a comparar.
 * @return true si el primer PCB tiene prioridad menor o igual al segundo.
 */
bool comparar_prioridad(void *a, void *b);

/**
 * Descripcion: Compara dos procesos según su prioridad heredada para insertar
 * un unico proceso nuevo en una lista LISTO ya ordenada (list_add_sorted). A
 * diferencia de comparar_prioridad, usa < estricto para que, ante un empate de
 * prioridad, el proceso recien llegado quede detras de los que ya estaban en
 * la cola con esa misma prioridad (ver comentario en la implementacion).
 * @param a Primer PCB a comparar.
 * @param b Segundo PCB a comparar.
 * @return true si el primer PCB tiene prioridad estrictamente menor al segundo.
 */
bool comparar_prioridad_insercion(void *a, void *b);

/**
 * Descripcion: Busca el proceso en ejecución con peor
 * prioridad de todos y peor que el proceso entrante.
 * @param pcb_entrante Proceso que podría provocar un desalojo.
 * @return PCB encontrado o NULL si no existe uno con peor prioridad.
 */
t_PCB *proceso_de_menor_prioridad(t_PCB *pcb_entrante);

/**
 * Descripcion: Manda EXECUTE_PROCESS por el socket de despacho de la CPU. No espera
 * confirmación: el proceso ya fue marcado EJECUTANDO por el caller antes de llamar
 * a esta función.
 * @param fd_dispatch Socket de despacho de la CPU.
 * @param pcb Proceso a ejecutar.
 * @return No retorna valor (void).
 */
void enviar_proceso_a_ejecutar(int fd_dispatch, t_PCB *pcb);

/**
 * Descripcion: Manda OP_INTERRUPCION por el socket de interrupciones de la CPU.
 * Es fire-and-forget: ese canal no tiene respuesta, la CPU reacciona devolviendo
 * el proceso por el socket de despacho (CHECK_INTERRUPT), que loop_escuchar_cpu
 * procesa de forma asíncrona.
 * @param fd_interrupt Socket de interrupciones de la CPU.
 * @param pid Proceso al que apunta la interrupción.
 * @param motivo Motivo del desalojo.
 * @return No retorna valor (void).
 */
void enviar_interupcion_a_proceso(int fd_interrupt, uint32_t pid, t_motivo_interrupcion motivo);

/**
 * Descripcion: Espera el tiempo correspondiente al quantum (recibido en `arg`) y,
 * si el proceso sigue ejecutándose en la misma CPU sin un desalojo ya pendiente,
 * marca el desalojo por INT_QUANTUM y envía la interrupción correspondiente.
 * @param arg Puntero a una estructura t_interruption (se libera adentro).
 * @return NULL siempre (valor de retorno requerido por pthread_create).
 */
void *esperar_quantum(void *arg);

/**
 * Descripcion: Busca una CPU libre dentro del listado de CPUs registradas, la marca
 * CPU_EJECUTANDO y la devuelve. Sólo cuenta como libre si además tiene sus dos
 * sockets (despacho e interrupciones) ya asociados.
 * @return Contexto de CPU libre (ya marcado CPU_EJECUTANDO) o NULL si no hay CPUs disponibles.
 */
t_cpu_context *buscar_cpu_libre();

/**
 * Descripcion: Libera una CPU, marcándola CPU_LIBRE y desvinculándola del
 * proceso que estaba ejecutando. Despierta al planificador por si había
 * trabajo esperando una CPU.
 * @param cpu CPU a liberar.
 * @return No retorna valor (void).
 */
void liberar_cpu(t_cpu_context *cpu);

/**
 * Descripcion: Hilo encargado de escuchar mensajes provenientes de una CPU (por
 * su socket de despacho: CPU_RUNING, CPU_FINISH, CHECK_INTERRUPT u OP_SYSCALL) y
 * actualizar el estado de los procesos asociados. Si la conexión se cae,
 * desregistra la CPU y termina.
 * @param arg Puntero a un t_cpu_context.
 * @return NULL siempre (valor de retorno requerido por pthread_create).
 */
void *loop_escuchar_cpu(void *arg);

/**
 * Descripcion: Hilo principal del planificador. Espera a que haya trabajo
 * (esperar_trabajo(), ver pausa.h) y despacha procesos LISTO a CPUs libres
 * mientras pueda.
 * @param arg No utilizado (requerido por la firma de pthread_create).
 * @return NULL (nunca retorna en la práctica: el ciclo es infinito).
 */
void *loop_planificador(void *arg);

/**
 * Descripcion: Inicializa la estructura global (listado_cpus) utilizada para
 * almacenar los contextos de CPUs registradas.
 * @return No retorna valor (void).
 */
void iniciar_cpus();

/**
 * Descripcion: Registra (o completa) el socket de despacho de una CPU. Si es la
 * primera vez que se ve ese id_cpu, crea su t_cpu_context; si ya tiene el otro
 * socket (interrupciones), la activa (arranca loop_escuchar_cpu).
 * @param fd Socket de despacho, ya con el handshake resuelto.
 * @param id_cpu Identificador mandado por OP_IDENTIFICAR_CPU.
 * @return No retorna valor (void).
 */
void registrar_cpu_dispatch(int fd, const char *id_cpu);

/**
 * Descripcion: Igual que registrar_cpu_dispatch(), pero para el socket de
 * interrupciones.
 * @param fd Socket de interrupciones, ya con el handshake resuelto.
 * @param id_cpu Identificador mandado por OP_IDENTIFICAR_CPU.
 * @return No retorna valor (void).
 */
void registrar_cpu_interrupt(int fd, const char *id_cpu);

/**
 * Descripcion: Saca la CPU de listado_cpus y libera sus recursos. Si tenía un
 * proceso cargado, lo manda de vuelta al frente de LISTO (no tuvo la culpa de
 * que se cayera la CPU). Se llama cuando loop_escuchar_cpu detecta que se
 * cerró la conexión de despacho.
 * @param cpu CPU a desregistrar.
 * @return No retorna valor (void).
 */
void desregistrar_cpu(t_cpu_context *cpu);

#endif
