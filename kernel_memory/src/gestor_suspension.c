#include "gestor_suspension.h"

#include <structs.h>
#include <stdlib.h>
#include <string.h>

#include "gestor_swap.h"          
#include "gestor_swap_bitmap.h"   
#include "gestor_swap_segmentos.h" 
#include "gestor_sticks.h"      
#include "km_stick_io.h"         

// Cantidad de bloques de swap necesarios con fragmentación interna
static uint32_t calcular_cant_bloques(uint32_t tamanio_real)
{
    return (tamanio_real + swap_block_size - 1) / swap_block_size;
}


static int copiar_segmento_a_swap(uint32_t pid, t_segmento *seg, void *contenido)
{
    uint32_t cant_bloques = calcular_cant_bloques((uint32_t)seg->tamanio);
    uint32_t *bloques_asignados = malloc(sizeof(uint32_t) * cant_bloques);

    for (uint32_t i = 0; i < cant_bloques; i++)
    {
        int32_t nro_bloque = gestor_swap_bitmap_asignar();
        if (nro_bloque == -1)
        {
            log_error(logger, "PID: %u - No hay bloques de swap libres para el segmento #%d",
                      pid, seg->id_segmento);

            // Deshacer lo ya asignado en este segmento
            for (uint32_t j = 0; j < i; j++)
                gestor_swap_bitmap_liberar(bloques_asignados[j]);
            free(bloques_asignados);
            return -1;
        }

        uint32_t offset = i * swap_block_size;
        uint32_t bytes_utiles = ((uint32_t)seg->tamanio - offset < swap_block_size)
                                     ? (uint32_t)seg->tamanio - offset
                                     : swap_block_size;

        uint8_t *buffer_bloque = malloc(swap_block_size);
        memset(buffer_bloque, 0, swap_block_size); // evita basura en el último bloque parcial
        memcpy(buffer_bloque, (char *)contenido + offset, bytes_utiles);

        if (swap_escribir_bloque((uint32_t)nro_bloque, buffer_bloque) == -1)
        {
            log_error(logger, "PID: %u - Error al escribir bloque #%d en swap (segmento #%d)",
                      pid, nro_bloque, seg->id_segmento);
            free(buffer_bloque);
            gestor_swap_bitmap_liberar((uint32_t)nro_bloque);
            for (uint32_t j = 0; j < i; j++)
                gestor_swap_bitmap_liberar(bloques_asignados[j]);
            free(bloques_asignados);
            return -1;
        }

        free(buffer_bloque);
        bloques_asignados[i] = (uint32_t)nro_bloque;
    }

    gestor_swap_segmentos_guardar(pid, (uint32_t)seg->id_segmento, (uint32_t)seg->tamanio,
                                   bloques_asignados, cant_bloques);

    free(bloques_asignados);
    return 0;
}

int suspender_proceso(uint32_t pid, t_list *tabla_segmentos, t_list *tabla_sticks)
{
    t_list *segmentos_pid = list_create();
    obtener_segmentos_por_pid(tabla_segmentos, (int)pid, segmentos_pid);

    int cantidad = list_size(segmentos_pid);
    int hubo_error = 0;

    log_info(logger, "PID: %u - Iniciando suspensión (%d segmentos)", pid, cantidad);

    for (int i = 0; i < cantidad && !hubo_error; i++)
    {
        t_segmento *seg = list_get(segmentos_pid, i);

        void *contenido = km_leer_rango_global(tabla_sticks, (uint32_t)seg->base, (uint32_t)seg->tamanio);
        if (contenido == NULL)
        {
            log_error(logger, "PID: %u - No se pudo leer el segmento #%d desde los sticks", pid, seg->id_segmento);
            hubo_error = 1;
            break;
        }

        if (copiar_segmento_a_swap(pid, seg, contenido) == -1)
        {
            free(contenido);
            hubo_error = 1;
            break;
        }

        free(contenido);

        
        eliminar_segmento_por_ids(tabla_segmentos, (int)pid, seg->id_segmento);

        log_info(logger, "PID: %u - Segmento #%d suspendido y liberado de memoria", pid, seg->id_segmento);
    }

  
    list_destroy(segmentos_pid);

    if (hubo_error)
        log_error(logger, "PID: %u - Suspensión incompleta", pid);
    else
        log_info(logger, "PID: %u - Suspensión completa", pid);

    return hubo_error ? -1 : 0;
}


static void *reconstruir_segmento_desde_swap(uint32_t pid, uint32_t indice_segmento, t_segmento_swap *seg)
{
    void *contenido = malloc(seg->tamanio_real);
    int cant_bloques = list_size(seg->bloques);

    for (int i = 0; i < cant_bloques; i++)
    {
        uint32_t *nro_bloque = list_get(seg->bloques, i);

        uint8_t *buffer_bloque = malloc(swap_block_size);
        if (swap_leer_bloque(*nro_bloque, buffer_bloque) == -1)
        {
            log_error(logger, "PID: %u - Error al leer bloque #%u de swap (segmento #%u)",
                      pid, *nro_bloque, indice_segmento);
            free(buffer_bloque);
            free(contenido);
            return NULL;
        }

        uint32_t offset = (uint32_t)i * swap_block_size;
        uint32_t bytes_utiles = (seg->tamanio_real - offset < swap_block_size)
                                     ? seg->tamanio_real - offset
                                     : swap_block_size;

        memcpy((char *)contenido + offset, buffer_bloque, bytes_utiles);
        free(buffer_bloque);
    }

    return contenido;
}

int des_suspender_proceso(uint32_t pid, t_list *tabla_segmentos, t_list *tabla_sticks, t_algoritmo algoritmo)
{
    t_list *segmentos_swap = gestor_swap_segmentos_obtener(pid);
    if (segmentos_swap == NULL)
    {
        log_warning(logger, "PID: %u - No tiene segmentos en swap para des-suspender", pid);
        return -1;
    }

    uint32_t memoria_total = 0;
    calcular_memoria_total(tabla_sticks, &memoria_total);

    int cantidad = list_size(segmentos_swap);
    int hubo_error = 0;

    log_info(logger, "PID: %u - Iniciando des-suspensión (%d segmentos)", pid, cantidad);

    for (int i = 0; i < cantidad && !hubo_error; i++)
    {
        t_segmento_swap *seg = list_get(segmentos_swap, i);

        void *contenido = reconstruir_segmento_desde_swap(pid, (uint32_t)i, seg);
        if (contenido == NULL)
        {
            hubo_error = 1;
            break;
        }

        int base_nueva = buscar_base_libre(tabla_segmentos, (int)seg->tamanio_real, (int)memoria_total, algoritmo);
        if (base_nueva == -1)
        {
            log_error(logger, "PID: %u - No hay hueco disponible para el segmento #%d (tamaño %u)",
                      pid, i, seg->tamanio_real);
            free(contenido);
            hubo_error = 1;
            break;
        }

        if (km_escribir_rango_global(tabla_sticks, (uint32_t)base_nueva, seg->tamanio_real, contenido) == -1)
        {
            log_error(logger, "PID: %u - Error al escribir el segmento #%d en los sticks", pid, i);
            free(contenido);
            hubo_error = 1;
            break;
        }

        free(contenido);

        agregar_segmento(tabla_segmentos, (int)pid, i, base_nueva, (int)seg->tamanio_real);

        // Recién ahora que el segmento quedó restaurado, se liberan sus bloques de swap.
        int cant_bloques = list_size(seg->bloques);
        for (int j = 0; j < cant_bloques; j++)
        {
            uint32_t *nro_bloque = list_get(seg->bloques, j);
            gestor_swap_bitmap_liberar(*nro_bloque);
        }

        log_info(logger, "PID: %u - Segmento #%d des-suspendido en base %d", pid, i, base_nueva);
    }

    if (!hubo_error)
        gestor_swap_segmentos_eliminar_pid(pid);

    gestor_swap_segmentos_liberar_lista(segmentos_swap);

    if (hubo_error)
        log_error(logger, "PID: %u - Des-suspensión incompleta", pid);
    else
        log_info(logger, "PID: %u - Des-suspensión completa", pid);

    return hubo_error ? -1 : 0;
}
