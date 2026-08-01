#include "gestor_instrucciones.h"

#include <commons/string.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int enviar_ok_memoria(int fd_conexion)
{
    int *resultado = malloc(sizeof(int));

    if (resultado == NULL)
    {
        return -1;
    }

    *resultado = 0;

    return enviar_y_eliminar_paquete(fd_conexion, OP_OK, resultado, sizeof(int));
}

int enviar_error_memoria(int fd_conexion)
{
    int *resultado = malloc(sizeof(int));

    if (resultado == NULL)
    {
        return -1;
    }

    *resultado = 0;

    return enviar_y_eliminar_paquete(fd_conexion, OP_ERROR, resultado, sizeof(int));
}

static t_dictionary *instrucciones_por_pid = NULL;
static char *scripts_basepath = NULL;
static pthread_mutex_t mutex_instrucciones = PTHREAD_MUTEX_INITIALIZER;

static char *construir_path_completo(const char *path_relativo)
{
    if (scripts_basepath == NULL || path_relativo == NULL)
    {
        return NULL;
    }

    const char *relativo = path_relativo;
    while (*relativo == '/')
    {
        relativo++;
    }

    size_t base_len = strlen(scripts_basepath);
    size_t rel_len = strlen(relativo);
    int necesita_barra = base_len > 0 && scripts_basepath[base_len - 1] != '/';

    char *path_completo = malloc(base_len + rel_len + (necesita_barra ? 2 : 1));
    if (path_completo == NULL)
    {
        return NULL;
    }

    if (necesita_barra)
    {
        sprintf(path_completo, "%s/%s", scripts_basepath, relativo);
    }
    else
    {
        sprintf(path_completo, "%s%s", scripts_basepath, relativo);
    }

    return path_completo;
}

static char *leer_archivo_completo(const char *path_completo)
{
    FILE *archivo = fopen(path_completo, "rb");
    if (archivo == NULL)
    {
        log_error(logger, "No se pudo abrir el archivo de instrucciones: %s", path_completo);
        return NULL;
    }

    if (fseek(archivo, 0, SEEK_END) != 0)
    {
        log_error(logger, "No se pudo posicionar al final del archivo: %s", path_completo);
        fclose(archivo);
        return NULL;
    }

    long tamanio_archivo = ftell(archivo);
    if (tamanio_archivo < 0)
    {
        log_error(logger, "No se pudo determinar el tamaño del archivo: %s", path_completo);
        fclose(archivo);
        return NULL;
    }

    rewind(archivo);

    char *contenido = malloc((size_t)tamanio_archivo + 1);
    if (contenido == NULL)
    {
        fclose(archivo);
        return NULL;
    }

    size_t leidos = fread(contenido, 1, (size_t)tamanio_archivo, archivo);
    contenido[leidos] = '\0';

    fclose(archivo);
    return contenido;
}

static t_list *cargar_lineas_instrucciones(const char *contenido)
{
    t_list *instrucciones = list_create();
    if (instrucciones == NULL)
    {
        return NULL;
    }

    char **lineas = string_split((char *)contenido, "\n");
    if (lineas == NULL)
    {
        return instrucciones;
    }

    for (int i = 0; lineas[i] != NULL; i++)
    {
        char *linea = lineas[i];
        size_t longitud = strlen(linea);

        if (longitud > 0 && linea[longitud - 1] == '\r')
        {
            linea[longitud - 1] = '\0';
        }

        list_add(instrucciones, strdup(linea));
    }

    string_array_destroy(lineas);
    return instrucciones;
}

void gestor_instrucciones_init(const char *basepath)
{
    pthread_mutex_lock(&mutex_instrucciones);

    if (scripts_basepath != NULL)
    {
        free(scripts_basepath);
        scripts_basepath = NULL;
    }

    if (instrucciones_por_pid != NULL)
    {
        t_list *listas = dictionary_elements(instrucciones_por_pid);
        for (int i = 0; i < list_size(listas); i++)
        {
            t_list *lista = list_get(listas, i);
            list_destroy_and_destroy_elements(lista, free);
        }
        list_destroy(listas);
        dictionary_destroy(instrucciones_por_pid);
        instrucciones_por_pid = NULL;
    }

    if (basepath != NULL)
    {
        scripts_basepath = strdup((char *)basepath);
    }

    instrucciones_por_pid = dictionary_create();

    pthread_mutex_unlock(&mutex_instrucciones);
}

void gestor_instrucciones_liberar(uint32_t pid)
{
    char *clave_pid = string_itoa((int)pid);
    if (clave_pid == NULL)
        return;

    pthread_mutex_lock(&mutex_instrucciones);
    if (instrucciones_por_pid != NULL && dictionary_has_key(instrucciones_por_pid, clave_pid))
    {
        t_list *lista = dictionary_remove(instrucciones_por_pid, clave_pid);
        list_destroy_and_destroy_elements(lista, free);
    }
    pthread_mutex_unlock(&mutex_instrucciones);

    free(clave_pid);
}

int gestor_instrucciones_cargar(uint32_t pid, const char *path_relativo)
{
    if (path_relativo == NULL)
    {
        return -1;
    }

    char *path_completo = construir_path_completo(path_relativo);
    if (path_completo == NULL)
    {
        return -1;
    }

    char *contenido = leer_archivo_completo(path_completo);
    free(path_completo);

    if (contenido == NULL)
    {
        return -1;
    }

    t_list *instrucciones = cargar_lineas_instrucciones(contenido);
    free(contenido);

    if (instrucciones == NULL)
    {
        return -1;
    }

    char *clave_pid = string_itoa((int)pid);
    if (clave_pid == NULL)
    {
        list_destroy_and_destroy_elements(instrucciones, free);
        return -1;
    }

    pthread_mutex_lock(&mutex_instrucciones);

    if (instrucciones_por_pid == NULL)
    {
        instrucciones_por_pid = dictionary_create();
    }

    if (dictionary_has_key(instrucciones_por_pid, clave_pid))
    {
        t_list *lista_anterior = dictionary_remove(instrucciones_por_pid, clave_pid);
        list_destroy_and_destroy_elements(lista_anterior, free);
    }

    dictionary_put(instrucciones_por_pid, clave_pid, instrucciones);

    pthread_mutex_unlock(&mutex_instrucciones);

    free(clave_pid);
    return 0;
}

char *gestor_instrucciones_obtener(uint32_t pid, uint32_t pc)
{
    char *clave_pid = string_itoa((int)pid);
    if (clave_pid == NULL)
    {
        return NULL;
    }

    pthread_mutex_lock(&mutex_instrucciones);

    if (instrucciones_por_pid == NULL || !dictionary_has_key(instrucciones_por_pid, clave_pid))
    {
        pthread_mutex_unlock(&mutex_instrucciones);
        free(clave_pid);
        return NULL;
    }

    t_list *instrucciones = dictionary_get(instrucciones_por_pid, clave_pid);
    char *instruccion = NULL;

    if (instrucciones != NULL && pc < (uint32_t)list_size(instrucciones))
    {
        instruccion = list_get(instrucciones, pc);
    }

    pthread_mutex_unlock(&mutex_instrucciones);
    free(clave_pid);

    return instruccion;
}

void gestor_instrucciones_destroy(void)
{
    pthread_mutex_lock(&mutex_instrucciones);

    if (instrucciones_por_pid != NULL)
    {
        t_list *listas = dictionary_elements(instrucciones_por_pid);
        for (int i = 0; i < list_size(listas); i++)
        {
            t_list *lista = list_get(listas, i);
            list_destroy_and_destroy_elements(lista, free);
        }
        list_destroy(listas);
        dictionary_destroy(instrucciones_por_pid);
        instrucciones_por_pid = NULL;
    }

    free(scripts_basepath);
    scripts_basepath = NULL;

    pthread_mutex_unlock(&mutex_instrucciones);
}
