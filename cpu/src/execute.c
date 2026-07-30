#include <errno.h>
#include <execute.h>
#include <mensajes.h>

// ============================================================================
// I/O contra un Memory Stick (patrón de fetch.c)
// ============================================================================

// Envía [dir_fisica][cantidad] con OP_MEMORY_READ y copia la respuesta en `destino`.
// Retorna 0 en éxito, -1 en error.
static int leer_stick(int fd_stick, uint32_t dir_fisica, uint32_t cantidad, void *destino)
{
    uint32_t size = sizeof(uint32_t) * 2;
    void *stream = malloc(size);
    if (stream == NULL)
        return -1;
    memcpy(stream, &dir_fisica, sizeof(uint32_t));
    memcpy((char *)stream + sizeof(uint32_t), &cantidad, sizeof(uint32_t));

    if (enviar_y_eliminar_paquete(fd_stick, OP_MEMORY_READ, stream, size) == -1)
        return -1;

    t_paquete *respuesta = recibir_paquete_socket(fd_stick);
    if (respuesta == NULL)
        return -1;

    if (respuesta->codigo_operacion != OP_OK || respuesta->buffer->size < cantidad)
    {
        eliminar_paquete(respuesta);
        return -1;
    }

    memcpy(destino, respuesta->buffer->stream, cantidad);
    eliminar_paquete(respuesta);
    return 0;
}

// Envía [dir_fisica][cantidad][datos] con OP_MEMORY_WRITE y espera OP_OK.
// Retorna 0 en éxito, -1 en error.
static int escribir_stick(int fd_stick, uint32_t dir_fisica, uint32_t cantidad, const void *datos)
{
    uint32_t size = sizeof(uint32_t) * 2 + cantidad;
    void *stream = malloc(size);
    if (stream == NULL)
        return -1;
    memcpy(stream, &dir_fisica, sizeof(uint32_t));
    memcpy((char *)stream + sizeof(uint32_t), &cantidad, sizeof(uint32_t));
    memcpy((char *)stream + sizeof(uint32_t) * 2, datos, cantidad);

    if (enviar_y_eliminar_paquete(fd_stick, OP_MEMORY_WRITE, stream, size) == -1)
    {
        log_error(logger, "## escribir_stick: falló el envío por fd=%d (%s)", fd_stick, strerror(errno));
        return -1;
    }

    t_paquete *respuesta = recibir_paquete_socket(fd_stick);
    if (respuesta == NULL)
    {
        log_error(logger, "## escribir_stick: sin respuesta por fd=%d (%s)", fd_stick, strerror(errno));
        return -1;
    }

    if (respuesta->codigo_operacion != OP_OK)
    {
        eliminar_paquete(respuesta);
        return -1;
    }

    eliminar_paquete(respuesta);
    return 0;
}

// ============================================================================
// Consolidación multi-stick: un acceso lógico puede caer en varios sticks.
// ============================================================================

// Interpreta hasta 4 bytes como entero sin signo, solo para el log de "Valor".
static uint32_t bytes_a_uint(const void *datos, uint32_t cantidad)
{
    uint32_t valor = 0;
    memcpy(&valor, datos, cantidad < 4 ? cantidad : 4);
    return valor;
}

// Lee todos los rangos hacia un buffer contiguo ya alocado (de tamaño total).
static int leer_rangos(t_list *rangos, void *buffer, t_PCB *pcb)
{
    uint32_t offset = 0;
    for (int i = 0; i < list_size(rangos); i++)
    {
        t_rango_fisico *r = list_get(rangos, i);
        if (leer_stick(r->fd, r->direccion_fisica, r->tamano, (char *)buffer + offset) != 0)
        {
            log_error(logger, "## PID: %u - Error leyendo del stick %d", pcb->PID, r->stick_id);
            return -1;
        }
        // Se loguea la dirección GLOBAL, no el offset local: dos posiciones de sticks
        // distintos comparten offset local (las dos serían "0") y el log queda ambiguo.
        log_info(logger, "## PID: %u - Acción: LEER - Dirección Física: %u - Valor: %u",
                 pcb->PID, r->direccion_global, bytes_a_uint((char *)buffer + offset, r->tamano));
        offset += r->tamano;
    }
    return 0;
}

// Escribe el buffer contiguo repartiéndolo entre los rangos.
static int escribir_rangos(t_list *rangos, const void *buffer, t_PCB *pcb)
{
    uint32_t offset = 0;
    for (int i = 0; i < list_size(rangos); i++)
    {
        t_rango_fisico *r = list_get(rangos, i);
        if (escribir_stick(r->fd, r->direccion_fisica, r->tamano, (const char *)buffer + offset) != 0)
        {
            log_error(logger, "## PID: %u - Error escribiendo en el stick %d", pcb->PID, r->stick_id);
            return -1;
        }
        log_info(logger, "## PID: %u - Acción: ESCRIBIR - Dirección Física: %u - Valor: %u",
                 pcb->PID, r->direccion_global, bytes_a_uint((const char *)buffer + offset, r->tamano));
        offset += r->tamano;
    }
    return 0;
}

// ============================================================================
// Instrucciones de memoria
// ============================================================================

// MOV_IN <reg>: lee de la dir. lógica de SI, guarda en <reg>.
static t_mem_status ejecutar_mov_in(t_instruccion_decodificada inst, t_PCB *pcb)
{
    char *reg = inst.argumentos[0];
    uint32_t dir = pcb->registros.SI;
    uint32_t tam = inst.tamano_operacion;

    log_info(logger, "## PID: %u - Ejecutando: %s - %s",
             pcb->PID, instruccion_a_string(inst.tipo), reg);

    t_resultado_traduccion trad = mmu_traducir(pcb, dir, tam);
    if (trad.status == MMU_SEG_FAULT)
        return MEM_SEG_FAULT;

    void *buffer = malloc(tam);
    if (buffer == NULL)
    {
        liberar_resultado_traduccion(&trad);
        return MEM_ERROR;
    }

    int rc = leer_rangos(trad.rangos, buffer, pcb);
    liberar_resultado_traduccion(&trad);
    if (rc != 0)
    {
        free(buffer);
        return MEM_ERROR;
    }

    // Guardar lo leído en el registro destino según su tamaño
    uint8_t *reg8 = obtener_registro_8(reg, pcb);
    if (reg8 != NULL)
        *reg8 = *(uint8_t *)buffer;
    else
    {
        uint32_t *reg32 = obtener_registro_32(reg, pcb);
        if (reg32 != NULL)
            memcpy(reg32, buffer, sizeof(uint32_t));
    }

    free(buffer);
    return MEM_OK;
}

// MOV_OUT <reg>: escribe el valor de <reg> en la dir. lógica de DI.
static t_mem_status ejecutar_mov_out(t_instruccion_decodificada inst, t_PCB *pcb)
{
    char *reg = inst.argumentos[0];
    uint32_t dir = pcb->registros.DI;
    uint32_t tam = inst.tamano_operacion;

    log_info(logger, "## PID: %u - Ejecutando: %s - %s",
             pcb->PID, instruccion_a_string(inst.tipo), reg);

    // Volcar el valor del registro a un buffer del tamaño de la operación
    void *buffer = malloc(tam);
    if (buffer == NULL)
        return MEM_ERROR;
    uint8_t *reg8 = obtener_registro_8(reg, pcb);
    if (reg8 != NULL)
        *(uint8_t *)buffer = *reg8;
    else
    {
        uint32_t *reg32 = obtener_registro_32(reg, pcb);
        if (reg32 != NULL)
            memcpy(buffer, reg32, sizeof(uint32_t));
    }

    t_resultado_traduccion trad = mmu_traducir(pcb, dir, tam);
    if (trad.status == MMU_SEG_FAULT)
    {
        free(buffer);
        return MEM_SEG_FAULT;
    }

    int rc = escribir_rangos(trad.rangos, buffer, pcb);
    liberar_resultado_traduccion(&trad);
    free(buffer);
    return rc == 0 ? MEM_OK : MEM_ERROR;
}

// COPY_MEM <reg>: copia desde la dir. de SI hacia la de DI, tantos bytes como el valor de <reg>.
static t_mem_status ejecutar_copy_mem(t_instruccion_decodificada inst, t_PCB *pcb)
{
    char *reg_tam = inst.argumentos[0];
    uint32_t origen = pcb->registros.SI;
    uint32_t destino = pcb->registros.DI;

    log_info(logger, "## PID: %u - Ejecutando: %s - %s",
             pcb->PID, instruccion_a_string(inst.tipo), reg_tam);

    // El tamaño es el VALOR del registro (no su ancho)
    uint32_t tam = 0;
    uint8_t *reg8 = obtener_registro_8(reg_tam, pcb);
    if (reg8 != NULL)
        tam = *reg8;
    else
    {
        uint32_t *reg32 = obtener_registro_32(reg_tam, pcb);
        if (reg32 != NULL)
            tam = *reg32;
    }
    if (tam == 0)
        return MEM_OK; // nada que copiar

    // Traducir ambas direcciones ANTES de tocar memoria (si cualquiera falla, no se copia nada)
    t_resultado_traduccion trad_origen = mmu_traducir(pcb, origen, tam);
    if (trad_origen.status == MMU_SEG_FAULT)
        return MEM_SEG_FAULT;

    t_resultado_traduccion trad_destino = mmu_traducir(pcb, destino, tam);
    if (trad_destino.status == MMU_SEG_FAULT)
    {
        liberar_resultado_traduccion(&trad_origen);
        return MEM_SEG_FAULT;
    }

    void *buffer = malloc(tam);
    if (buffer == NULL)
    {
        liberar_resultado_traduccion(&trad_origen);
        liberar_resultado_traduccion(&trad_destino);
        return MEM_ERROR;
    }

    t_mem_status resultado = MEM_OK;
    if (leer_rangos(trad_origen.rangos, buffer, pcb) != 0 ||
        escribir_rangos(trad_destino.rangos, buffer, pcb) != 0)
        resultado = MEM_ERROR;

    free(buffer);
    liberar_resultado_traduccion(&trad_origen);
    liberar_resultado_traduccion(&trad_destino);
    return resultado;
}

// ============================================================================
// Dispatch
// ============================================================================

t_mem_status execute(t_instruccion_decodificada instruccion, t_PCB *pcb)
{
    switch (instruccion.tipo)
    {
    case INST_SET:
        instruccion_set(instruccion, pcb);
        return MEM_OK;

    case INST_SUM:
        instruccion_sum(instruccion, pcb);
        return MEM_OK;

    case INST_SUB:
        instruccion_sub(instruccion, pcb);
        return MEM_OK;

    case INST_NOOP:
        instruccion_noop(pcb);
        return MEM_OK;

    case INST_JNZ:
        instruccion_jnz(instruccion, pcb);
        return MEM_OK;

    case INST_MOV_IN:
        return ejecutar_mov_in(instruccion, pcb);

    case INST_MOV_OUT:
        return ejecutar_mov_out(instruccion, pcb);

    case INST_COPY_MEM:
        return ejecutar_copy_mem(instruccion, pcb);

    default:
        log_debug(logger, "## PID: %d - Instruccion no implementada: %d", pcb->PID, instruccion.tipo);
        return MEM_OK;
    }
}
