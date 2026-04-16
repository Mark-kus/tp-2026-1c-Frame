#include "main.h"

int main(int argc, char *argv[])
{
    char *puerto_escucha;

    t_config *config = config_create("kernel_memory.config");
    t_log *logger = log_create("kernel_memory.log", "MEMORIA", true, LOG_LEVEL_INFO);

    puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");
    int server_fd = iniciar_servidor(puerto_escucha, logger);
    log_info(logger, "Servidor listo para recibir al cliente");
    int cliente_fd = esperar_cliente(server_fd, logger);
    int num;
}
