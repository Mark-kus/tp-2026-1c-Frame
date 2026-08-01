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

/**
 * Descripcion: Crea (o abre) el archivo de swap en el path indicado, reserva su tamaño total
 * mediante ftruncate y calcula la cantidad de bloques a partir del tamaño de bloque recibido.
 * @param path Ruta del archivo de swap a crear/abrir.
 * @param size_total Tamaño total en bytes que debe tener el archivo de swap.
 * @param block_size Tamaño en bytes de cada bloque del swap.
 * @return Puntero a la estructura t_swap_file inicializada, o NULL si no se pudo abrir/crear el archivo o reservar su tamaño.
 */
t_swap_file *swap_file_inicializar(char *path, uint32_t size_total, uint32_t block_size);

/**
 * Descripcion: Valida que un número de bloque se encuentre dentro del rango de bloques disponibles del swap.
 * @param swap Estructura del swap sobre la que se valida el número de bloque.
 * @param nro_bloque Número de bloque a validar.
 * @return 0 si el bloque es válido, -1 si el número de bloque es igual o mayor a la cantidad de bloques del swap.
 */
int swap_file_validar_bloque(t_swap_file *swap, uint32_t nro_bloque);

/**
 * Descripcion: Lee el contenido de un bloque del archivo de swap (validando previamente el número de bloque)
 * y lo copia en el buffer recibido usando pread en el offset correspondiente.
 * @param swap Estructura del swap desde la cual se lee el bloque.
 * @param nro_bloque Número de bloque a leer.
 * @param buffer Buffer donde se almacena el contenido leído del bloque.
 * @return 0 si la lectura fue exitosa, -1 si el bloque era inválido o si falló la lectura (pread).
 */
int swap_file_leer_bloque(t_swap_file *swap, uint32_t nro_bloque, void *buffer);

/**
 * Descripcion: Escribe el contenido del buffer recibido en un bloque del archivo de swap (validando
 * previamente el número de bloque) usando pwrite en el offset correspondiente.
 * @param swap Estructura del swap sobre la cual se escribe el bloque.
 * @param nro_bloque Número de bloque a escribir.
 * @param buffer Buffer con el contenido a escribir en el bloque.
 * @return 0 si la escritura fue exitosa, -1 si el bloque era inválido o si falló la escritura (pwrite).
 */
int swap_file_escribir_bloque(t_swap_file *swap, uint32_t nro_bloque, void *buffer);

/**
 * Descripcion: Libera los recursos del swap, cerrando el file descriptor del archivo y liberando
 * la memoria de la estructura t_swap_file. No hace nada si el puntero recibido es NULL.
 * @param swap Estructura del swap a destruir.
 * @return No retorna valor (void).
 */
void swap_file_destruir(t_swap_file *swap);

#endif