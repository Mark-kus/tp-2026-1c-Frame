#include "mmu.h"

#include <stdlib.h>
#include <string.h>

static t_list *sticks = NULL;
static uint32_t tam_max_segmento = 0;

void mmu_init(t_list *sticks_globales, uint32_t tam_max_seg)
{
    sticks = sticks_globales;
    tam_max_segmento = tam_max_seg;
    log_info(logger, "## MMU inicializada (TAM_MAX_SEGMENTO=%u, sticks=%d)",
             tam_max_segmento, sticks ? list_size(sticks) : 0);
}

// Busca el stick cuyo rango [inicio_global, inicio_global + tamano) contiene cursor.
static t_stick_info *stick_que_contiene(uint32_t cursor)
{
    if (sticks == NULL)
        return NULL;

    for (int i = 0; i < list_size(sticks); i++)
    {
        t_stick_info *s = list_get(sticks, i);
        if (cursor >= s->inicio_global && cursor < s->inicio_global + s->tamano)
            return s;
    }
    return NULL;
}

t_resultado_traduccion mmu_traducir(t_PCB *pcb, uint32_t dir_logica, uint32_t tamano_bytes)
{
    t_resultado_traduccion resultado = {.status = MMU_SEG_FAULT, .rangos = NULL};

    if (pcb == NULL || tam_max_segmento == 0)
    {
        log_error(logger, "## MMU: llamada inválida (pcb=%p, tam_max=%u)", (void *)pcb, tam_max_segmento);
        return resultado;
    }

    uint32_t num_seg = dir_logica / tam_max_segmento;
    uint32_t desplaz = dir_logica % tam_max_segmento;

    // 1) el proceso nunca creó un segmento con ese índice
    if (num_seg >= pcb->tabla_segmentos.cantidad)
    {
        log_error(logger, "## PID: %u - SEG_FAULT: segmento %u inexistente (tiene %u)",
                  pcb->PID, num_seg, pcb->tabla_segmentos.cantidad);
        return resultado;
    }

    t_segmento *entrada = list_get(pcb->tabla_segmentos.entradas, num_seg);

    if (entrada == NULL)
    {
        return resultado;
    }

    // 2) el acceso se sale del segmento
    if (desplaz + tamano_bytes > entrada->tamanio)
    {
        log_error(logger, "## PID: %u - SEG_FAULT: acceso fuera del segmento %u (desplaz=%u + tamano=%u > seg_tamano=%u)",
                  pcb->PID, num_seg, desplaz, tamano_bytes, entrada->tamanio);
        return resultado;
    }

    // 3) armar rangos por stick
    uint32_t cursor = entrada->base + desplaz;
    uint32_t restante = tamano_bytes;
    t_list *rangos = list_create();

    while (restante > 0)
    {
        t_stick_info *s = stick_que_contiene(cursor);
        if (s == NULL)
        {
            // Dirección física global fuera de todo stick configurado: bug de config
            log_error(logger, "## PID: %u - MMU: dir_fisica_global=%u fuera de los sticks configurados",
                      pcb->PID, cursor);
            list_destroy_and_destroy_elements(rangos, free);
            return resultado;
        }

        uint32_t offset_local = cursor - s->inicio_global;
        uint32_t disponibles = s->tamano - offset_local;
        uint32_t bytes_aca = restante < disponibles ? restante : disponibles;

        t_rango_fisico *r = malloc(sizeof(t_rango_fisico));
        if (r == NULL)
        {
            list_destroy_and_destroy_elements(rangos, free);
            return resultado;
        }
        r->stick_id = s->stick_id;
        r->direccion_fisica = offset_local;
        r->tamano = bytes_aca;
        list_add(rangos, r);

        cursor += bytes_aca;
        restante -= bytes_aca;
    }

    resultado.status = MMU_OK;
    resultado.rangos = rangos;
    log_info(logger, "## PID: %u - Traducción OK: dir_logica=%u → %d rango(s)",
             pcb->PID, dir_logica, list_size(rangos));
    return resultado;
}

void liberar_resultado_traduccion(t_resultado_traduccion *r)
{
    if (r == NULL || r->rangos == NULL)
        return;
    list_destroy_and_destroy_elements(r->rangos, free);
    r->rangos = NULL;
}

void mmu_destroy(void)
{
    if (sticks != NULL)
    {
        list_destroy_and_destroy_elements(sticks, free);
        sticks = NULL;
    }
    tam_max_segmento = 0;
}
