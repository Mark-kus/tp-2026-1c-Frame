#include "main.h"

t_log *logger;

int main(int argc, char *argv[])
{
    t_config *config;
    char *puerto_escucha;

    config = iniciar_config("kernel_memory.config");
    logger = iniciar_logger("kernel_memory.log", "MEMORIA");

    puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");
    int server_fd = iniciar_servidor(puerto_escucha);
    log_info(logger, "Servidor listo para recibir al cliente");
    int cliente_fd = esperar_cliente(server_fd);
}
