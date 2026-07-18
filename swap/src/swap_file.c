#include "swap_file.h"

t_swap_file *swap_file_inicializar(char *path, uint32_t size_total, uint32_t block_size)
{
    t_swap_file *swap = malloc(sizeof(t_swap_file));

    swap->path = path;
    swap->size_total = size_total;
    swap->block_size = block_size;
    swap->cant_bloques = size_total / block_size;

    swap->fd = open(path, O_RDWR | O_CREAT, 0644);
    if (swap->fd == -1)
    {
        log_error(logger, "No se pudo abrir/crear el archivo de swap: %s", path);
        free(swap);
        return NULL;
    }

    if (ftruncate(swap->fd, size_total) == -1)
    {
        log_error(logger, "No se pudo reservar el tamaño del archivo de swap");
        close(swap->fd);
        free(swap);
        return NULL;
    }

    log_info(logger, "Swap inicializado. Path: %s | Tamaño total: %u | Tamaño de bloque: %u | Bloques: %u",
             path, size_total, block_size, swap->cant_bloques);

    return swap;
}

int swap_file_validar_bloque(t_swap_file *swap, uint32_t nro_bloque)
{
    if (nro_bloque >= swap->cant_bloques)
    {
        log_error(logger, "Numero de bloque invalido: %u (max valido: %u)", nro_bloque, swap->cant_bloques - 1);
        return -1;
    }
    return 0;
}

int swap_file_leer_bloque(t_swap_file *swap, uint32_t nro_bloque, void *buffer)
{
    if (swap_file_validar_bloque(swap, nro_bloque) == -1)
        return -1;

    off_t offset = (off_t)nro_bloque * swap->block_size;

    if (pread(swap->fd, buffer, swap->block_size, offset) == -1)
    {
        log_error(logger, "Error al leer bloque #%u", nro_bloque);
        return -1;
    }

    log_info(logger, "Lectura de bloque #%u OK", nro_bloque);
    return 0;
}

int swap_file_escribir_bloque(t_swap_file *swap, uint32_t nro_bloque, void *buffer)
{
    if (swap_file_validar_bloque(swap, nro_bloque) == -1)
        return -1;

    off_t offset = (off_t)nro_bloque * swap->block_size;

    if (pwrite(swap->fd, buffer, swap->block_size, offset) == -1)
    {
        log_error(logger, "Error al escribir bloque #%u", nro_bloque);
        return -1;
    }

    log_info(logger, "Escritura de bloque #%u OK", nro_bloque);
    return 0;
}

void swap_file_destruir(t_swap_file *swap)
{
    if (swap == NULL)
        return;
    close(swap->fd);
    free(swap);
}
