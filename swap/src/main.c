#include "main.h"

t_log *logger;

int main(int argc, char *argv[])
{
    if (argc < 2)
    {
        fprintf(stderr, "Uso: %s <path_archivo_config>\n", argv[0]);
        abort();
    }

    char *path_config = argv[1];

    t_config *config = config_create(path_config);
    if (config == NULL)
    {
        fprintf(stderr, "No se pudo cargar el archivo de configuración: %s\n", path_config);
        abort();
    }

    char *log_level = config_get_required(config, "LOG_LEVEL");

    logger = log_create("swap.log", "SWAP", true, log_level_from_string(log_level));
    if (logger == NULL)
    {
        config_destroy(config);
        abort();
    }

    char *ip_memory = config_get_required(config, "IP_KERNEL_MEMORY");
    char *puerto_memory = config_get_required(config, "PORT_KERNEL_MEMORY");
    char *swap_file_path = config_get_required(config, "SWAP_FILE_PATH");
    uint32_t swap_file_size = (uint32_t)atoi(config_get_required(config, "SWAP_FILE_SIZE"));
    uint32_t block_size = (uint32_t)atoi(config_get_required(config, "BLOCK_SIZE"));

    log_info(logger, "Archivo de configuración leído correctamente");
    log_info(logger, "IP: %s", ip_memory);
	log_info(logger, "PORT_KERNEL_MEMORY: %s", puerto_memory);

    t_swap_file *swap = swap_file_inicializar(swap_file_path, swap_file_size, block_size);
    if (swap == NULL)
    {
        log_error(logger, "No se pudo inicializar el archivo de swap");
        config_destroy(config);
        log_destroy(logger);
        abort();
    }

    int socket_kernel = crear_conexion(ip_memory, puerto_memory);

    if (socket_kernel == -1)
    {
        log_error(logger, "No se pudo conectar a Kernel Memory");
        swap_file_destruir(swap);
        config_destroy(config);
        log_destroy(logger);
        abort();
    }

    log_info(logger, "## Conectado a Kernel Memory");

    if (_realizar_handshake_cliente(socket_kernel,ROLE_SWAP) == -1)
    {
        close(socket_kernel);
        swap_file_destruir(swap);
        config_destroy(config);
        log_destroy(logger);
        abort();
    }

    swap_informar_tamanios(socket_kernel, swap);

    swap_atender_kernel(socket_kernel, swap);

    close(socket_kernel);
    swap_file_destruir(swap);
    config_destroy(config);
    log_destroy(logger);

    return 0;
}
