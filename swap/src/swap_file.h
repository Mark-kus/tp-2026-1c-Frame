#ifndef SWAP_FILE_H_
#define SWAP_FILE_H_

#include <stdint.h>
#include <stdlib.h>
#include <fcntl.h> //open y flags C/POSIX
#include <unistd.h>
#include <commons/log.h>

extern t_log *logger;

typedef struct
{
    char *path;
    uint32_t size_total;
    uint32_t block_size;
    uint32_t cant_bloques;
    int fd;
} t_swap_file;

t_swap_file *swap_file_inicializar(char *path, uint32_t size_total, uint32_t block_size);
int swap_file_validar_bloque(t_swap_file *swap, uint32_t nro_bloque);
int swap_file_leer_bloque(t_swap_file *swap, uint32_t nro_bloque, void *buffer);
int swap_file_escribir_bloque(t_swap_file *swap, uint32_t nro_bloque, void *buffer);
void swap_file_destruir(t_swap_file *swap);

#endif