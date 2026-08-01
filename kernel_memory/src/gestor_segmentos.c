#include "gestor_segmentos.h"

int pid_a_borrar;
int id_segmento_a_borrar;
int pid_a_filtrar;

pthread_mutex_t mutex_tabla_segmentos;

t_list *inicializar_tabla_segmentos()
{
    pthread_mutex_init(&mutex_tabla_segmentos, NULL);
    return list_create();
}

void agregar_segmento(t_list *lista, int pid, int id_segmento, int base, int tamanio)
{
    t_segmento *nuevo_segmento = malloc(sizeof(t_segmento));
    nuevo_segmento->pid = pid;
    nuevo_segmento->id_segmento = id_segmento;
    nuevo_segmento->base = base;
    nuevo_segmento->tamanio = tamanio;

    pthread_mutex_lock(&mutex_tabla_segmentos);
    list_add(lista, nuevo_segmento);
    pthread_mutex_unlock(&mutex_tabla_segmentos);
}

static bool _es_el_segmento_a_borrar(void *ptr)
{
    t_segmento *segmento = (t_segmento *)ptr;
    return (segmento->pid == pid_a_borrar) && (segmento->id_segmento == id_segmento_a_borrar);
}

static void destruir_segmento(void *ptr)
{

    free(ptr);
}

void eliminar_segmento_por_ids(t_list *lista, int pid, int id_segmento)
{
    pthread_mutex_lock(&mutex_tabla_segmentos);

    pid_a_borrar = pid;
    id_segmento_a_borrar = id_segmento;

    list_remove_and_destroy_by_condition(lista, _es_el_segmento_a_borrar, destruir_segmento);

    pthread_mutex_unlock(&mutex_tabla_segmentos);
}

t_segmento *buscar_segmento_por_ids(t_list *lista, int pid, int id_segmento)
{
    pthread_mutex_lock(&mutex_tabla_segmentos);

    pid_a_borrar = pid;
    id_segmento_a_borrar = id_segmento;

    t_segmento *segmento = list_find(lista, _es_el_segmento_a_borrar);

    pthread_mutex_unlock(&mutex_tabla_segmentos);

    return segmento;
}

static bool _menor_base(void *a, void *b)
{
    t_segmento *seg_a = (t_segmento *)a;
    t_segmento *seg_b = (t_segmento *)b;
    return seg_a->base <= seg_b->base;
}

void compactar_memoria(t_list *lista_segmentos, t_list *tabla_de_sticks, void (*funcion_corrimiento)(t_list *tabla_de_sticks, int base_vieja, int base_nueva, int tamanio))
{

    pthread_mutex_lock(&mutex_tabla_segmentos);

    list_sort(lista_segmentos, _menor_base);

    int base_actual_compactada = 0;
    int cantidad_segmentos = list_size(lista_segmentos);

    for (int i = 0; i < cantidad_segmentos; i++)
    {
        t_segmento *segmento = (t_segmento *)list_get(lista_segmentos, i);

        if (segmento->base != base_actual_compactada)
        {

            int base_vieja = segmento->base;

            segmento->base = base_actual_compactada;

            funcion_corrimiento(tabla_de_sticks, base_vieja, base_actual_compactada, segmento->tamanio);
        }

        base_actual_compactada += segmento->tamanio;
    }

    pthread_mutex_unlock(&mutex_tabla_segmentos);
}

int buscar_base_libre(t_list *lista, int tamanio_requerido, int tamanio_memoria, t_algoritmo algoritmo)
{
    int mejor_base = -1;

    int tamanio_mejor_hueco = (algoritmo == BEST) ? (tamanio_memoria + 1) : -1;

    pthread_mutex_lock(&mutex_tabla_segmentos);

    list_sort(lista, _menor_base);

    int base_libre_actual = 0;
    int cantidad_segmentos = list_size(lista);

    for (int i = 0; i < cantidad_segmentos; i++)
    {
        t_segmento *segmento = (t_segmento *)list_get(lista, i);

        int hueco_tamanio = segmento->base - base_libre_actual;

        if (hueco_tamanio >= tamanio_requerido)
        {
            if (algoritmo == BEST && hueco_tamanio < tamanio_mejor_hueco)
            {
                mejor_base = base_libre_actual;
                tamanio_mejor_hueco = hueco_tamanio;
            }
            else if (algoritmo == WORST && hueco_tamanio > tamanio_mejor_hueco)
            {
                mejor_base = base_libre_actual;
                tamanio_mejor_hueco = hueco_tamanio;
            }
        }

        base_libre_actual = segmento->base + segmento->tamanio;
    }

    int hueco_final_tamanio = tamanio_memoria - base_libre_actual;

    if (hueco_final_tamanio >= tamanio_requerido)
    {
        if (algoritmo == BEST && hueco_final_tamanio < tamanio_mejor_hueco)
        {
            mejor_base = base_libre_actual;
        }
        else if (algoritmo == WORST && hueco_final_tamanio > tamanio_mejor_hueco)
        {
            mejor_base = base_libre_actual;
        }
    }

    pthread_mutex_unlock(&mutex_tabla_segmentos);

    return mejor_base;
}

static bool _es_del_pid(void *ptr)
{
    t_segmento *segmento = (t_segmento *)ptr;
    return segmento->pid == pid_a_filtrar;
}

void obtener_segmentos_por_pid(t_list *tabla_segmentos, int pid, t_list *lista_destino)
{

    pthread_mutex_lock(&mutex_tabla_segmentos);

    pid_a_filtrar = pid;

    t_list *segmentos_filtrados = list_filter(tabla_segmentos, _es_del_pid);

    list_add_all(lista_destino, segmentos_filtrados);

    list_destroy(segmentos_filtrados);

    pthread_mutex_unlock(&mutex_tabla_segmentos);
}
