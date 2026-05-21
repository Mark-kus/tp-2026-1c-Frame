#ifndef CORTE__PLAZO_H_
#define CORTE__PLAZO_H_

#include <commons/string.h>
#include <commons/config.h>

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

    int nivel_de_prioridad;
    t_algoritmo_planificacion algoritmo_de_la_cola;

    union {
        config_cola_FIFO fifo;
        config_cola_RR rr;
    } config;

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

    t_list *cola_de_procesos;

} t_planificador;

/* =========================
FUNCIONES
========================= */
// Funciones auxiliares
int planificador_de_string_a_enum(const char *codigo);
char* planificador_de_enum_a_string(int codigo);

// Inicializar y destruir planificador
t_planificador inicializar_planificador(t_config *config);
t_planificador inicializar_fifo(t_config *config);
t_planificador inicializar_rr(t_config *config);
t_planificador inicializar_cmn(t_config *config);
void destruir_planificador(t_planificador* planificador);

// contexto de ejecucion de procesos
void solicitar_contexto_proceso(t_PCB *pcb);
void enviar_contexto_proceso(t_PCB *pcb);
void liberar_contexto_proceso(t_PCB *pcb);
void desalojar_proceso(t_PCB *pcb, t_planificador *planificador);

//Ejecucion de planificadores
void ejecutar_fifo();
void ejecutar_rr();
void ejecutar_cmn();

#endif