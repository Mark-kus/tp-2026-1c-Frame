#ifndef CORTE__PLAZO_H_
#define CORTE__PLAZO_H_

#include "estado_proceso.h"
#include "main.h"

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

    t_queue *cola_de_procesos;

} planificador;

/* =========================
FUNCIONES
========================= */
int planificador_de_string_a_enum(const char *codigo);
char* planificador_de_enum_a_string(int codigo);
void inicializar_planificador(t_algoritmo_planificacion algoritmo);
void ejecutar_fifo(t_PCB *pcb);


extern t_list *cola_de_listos;

#endif