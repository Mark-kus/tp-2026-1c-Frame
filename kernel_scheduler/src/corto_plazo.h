#ifndef CORTO_PLAZO_H_
#define CORTO_PLAZO_H_

#include <commons/string.h>
#include <commons/config.h>
#include <commons/log.h>
#include <pthread.h>
#include <stdbool.h>

#include "estado_procesos.h"
#include "mensajes.h"
#include "structs.h"

extern t_log *logger;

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

    int nivel_de_prioridad;
    t_algoritmo_planificacion algoritmo_de_la_cola;

    union {
        config_cola_FIFO fifo;
        config_cola_RR rr;
    } config;

    t_list* cola_cmn;
} config_cola_CMN;
    
// Configuraciónes de la tabla de CMN -------------------------------------
typedef struct {

    config_cola_CMN* colas;

    int cantidad_niveles_prioridad;

    int desalojo_habilitado;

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
    bool libre;

    pthread_mutex_t mutex;

    t_PCB* pcb;

} t_cpu_context;

/* =========================
FUNCIONES
========================= */
// Funciones auxiliares
t_algoritmo_planificacion planificador_de_string_a_enum(const char *codigo);
char* planificador_de_enum_a_string(t_algoritmo_planificacion codigo);


// Inicializar y destruir planificador
t_planificador inicializar_planificador(t_config *config);
t_planificador inicializar_fifo(t_config *config);
t_planificador inicializar_rr(t_config *config);
t_planificador inicializar_cmn(t_config *config);

// contexto de ejecucion de procesos
void desalojar_proceso(t_PCB *pcb);

//Ejecucion de planificadores
void ejecutar_fifo(int fd_conexion_cpu);
void ejecutar_rr(int fd_conexion_cpu);
void ejecutar_cmn(int fd_conexion_cpu);

//Funciones de comunicación con CPU
void enviar_proceso_a_ejecutar(int fd_conexion_cpu, t_PCB *pcb);
void enviar_interupcion_a_proceso(int fd_conexion_cpu, t_PCB *pcb);
void* esperar_quantum(void* arg);
void loop_esperar_respuesta_cpu(int fd_conexion_cpu, t_PCB *pcb);

// Funciones para implementación con múltiples CPUs
t_cpu_context* buscar_cpu_libre();
void liberar_cpu(t_cpu_context* cpu);
void* loop_escuchar_cpu(void* arg);
void* loop_planificador(void* arg);
void iniciar_cpus();

extern t_log* logger;
extern t_planificador* planificador; // el planificador sera una variable global en main.c para que pueda ser accedida por las funciones de ejecución y desalojo
extern t_list* listado_cpus;

#endif