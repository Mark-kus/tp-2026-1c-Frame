#include "mmu.h"

#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static t_list *sticks = NULL;
static uint32_t tam_max_segmento = 0;
static t_refresco_layout refrescar_layout = NULL;

void mmu_init(t_list *sticks_globales, uint32_t tam_max_seg)
{
    sticks = sticks_globales;
    tam_max_segmento = tam_max_seg;
    log_info(logger, "## MMU inicializada (TAM_MAX_SEGMENTO=%u, sticks=%d)",
             tam_max_segmento, sticks ? list_size(sticks) : 0);
}

void mmu_set_refresco_layout(t_refresco_layout refresco)
{
    refrescar_layout = refresco;
}

void mmu_actualizar_sticks(t_list *sticks_globales)
{
    t_list *anterior = sticks;
    sticks = sticks_globales;

    if (anterior != NULL)
        list_destroy_and_destroy_elements(anterior, free);

    log_info(logger, "## MMU actualizada: ahora conoce %d stick(s)",
             sticks ? list_size(sticks) : 0);
}

int mmu_cantidad_sticks(void)
{
    return sticks != NULL ? list_size(sticks) : 0;
}

int mmu_fd_de_stick(int stick_id)
{
    if (sticks == NULL)
        return -1;

    for (int i = 0; i < list_size(sticks); i++)
    {
        t_stick_info *s = list_get(sticks, i);
        if (s->stick_id == stick_id)
            return s->fd;
    }

    return -1;
}

// Busca la entrada del segmento `num_seg` por su ID.
//
// No se puede indexar por posicion: Kernel Memory manda solo los segmentos vivos del
// proceso, asi que tras un MEM_FREE la tabla queda rala y la posicion i deja de ser el
// segmento i. Ej. (MEMORIA_PRE_1.prc): se crean los segmentos 0..3, se liberan el 0 y
// el 2, se crea el 4 -> llegan [1,3,4]; indexando, el segmento 1 devolveria el 3 y los
// segmentos 3 y 4 darian SEG_FAULT siendo validos.
static t_segmento *buscar_entrada_por_id(t_PCB *pcb, uint32_t num_seg)
{
    if (pcb->tabla_segmentos.entradas == NULL)
        return NULL;

    for (uint32_t i = 0; i < pcb->tabla_segmentos.cantidad; i++)
    {
        t_segmento *entrada = &pcb->tabla_segmentos.entradas[i];
        if (entrada->id_segmento >= 0 && (uint32_t)entrada->id_segmento == num_seg)
            return entrada;
    }

    return NULL;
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

// ¿El tramo [inicio, inicio + tamano) cae entero dentro de sticks que conocemos?
static bool rango_cubierto(uint32_t inicio, uint32_t tamano)
{
    uint32_t cursor = inicio;
    uint32_t restante = tamano;

    while (restante > 0)
    {
        t_stick_info *s = stick_que_contiene(cursor);
        if (s == NULL)
            return false;

        uint32_t disponibles = s->tamano - (cursor - s->inicio_global);
        uint32_t bytes_aca = restante < disponibles ? restante : disponibles;

        cursor += bytes_aca;
        restante -= bytes_aca;
    }

    return true;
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

    // 1) el proceso nunca creó ese segmento, o ya lo liberó con MEM_FREE
    t_segmento *entrada = buscar_entrada_por_id(pcb, num_seg);

    if (entrada == NULL)
    {
        log_error(logger, "## PID: %u - SEG_FAULT: el proceso no tiene el segmento %u (tiene %u segmentos vivos)",
                  pcb->PID, num_seg, pcb->tabla_segmentos.cantidad);
        return resultado;
    }

    // 2) el acceso se sale del segmento
    if (desplaz + tamano_bytes > entrada->tamanio)
    {
        log_error(logger, "## PID: %u - SEG_FAULT: acceso fuera del segmento %u (desplaz=%u + tamano=%u > seg_tamano=%u)",
                  pcb->PID, num_seg, desplaz, tamano_bytes, entrada->tamanio);
        return resultado;
    }

    // 3) el segmento es válido, pero puede vivir en un stick que se enchufó después de
    // que arrancamos y que por lo tanto no está en nuestro layout. Antes de dar un
    // SEG_FAULT sobre una dirección perfectamente buena, se re-pide el layout una vez.
    uint32_t inicio_fisico = entrada->base + desplaz;

    if (!rango_cubierto(inicio_fisico, tamano_bytes) && refrescar_layout != NULL)
    {
        log_warning(logger, "## PID: %u - dir_fisica_global=%u fuera del layout conocido; re-pidiendo el layout a Kernel Memory",
                    pcb->PID, inicio_fisico);
        refrescar_layout();
    }

    // 4) armar rangos por stick
    uint32_t cursor = inicio_fisico;
    uint32_t restante = tamano_bytes;
    t_list *rangos = list_create();

    while (restante > 0)
    {
        t_stick_info *s = stick_que_contiene(cursor);
        if (s == NULL)
        {
            // Ya se reintentó con el layout fresco: la dirección de verdad no existe.
            log_error(logger, "## PID: %u - MMU: dir_fisica_global=%u fuera de todos los sticks conocidos",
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
        r->fd = s->fd; // el fd viaja con el rango: execute ya no indexa ningun array
        r->direccion_fisica = offset_local;
        r->direccion_global = cursor; // para el log: el offset local se repite entre sticks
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
        // La MMU es dueña del layout, y el layout incluye los sockets: cerrarlos acá
        // evita que el modulo CPU tenga que llevar una lista paralela de fds.
        for (int i = 0; i < list_size(sticks); i++)
        {
            t_stick_info *s = list_get(sticks, i);
            if (s->fd >= 0)
                close(s->fd);
        }

        list_destroy_and_destroy_elements(sticks, free);
        sticks = NULL;
    }

    refrescar_layout = NULL;
    tam_max_segmento = 0;
}
