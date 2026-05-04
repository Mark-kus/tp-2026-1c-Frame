#include "main.h"

// Definir logger como variable global
t_log *logger;

int main(int argc, char *argv[])
{
	if (argc < 2)
	{
		fprintf(stderr, "Uso: %s <path_archivo_config>\n", argv[0]);
		return EXIT_FAILURE;
	}

	char *path_config = argv[1];

	t_config *config = config_create(path_config);
	if (config == NULL)
	{
		fprintf(stderr, "No se pudo cargar el archivo de configuración: %s\n", path_config);
		return EXIT_FAILURE;
	}

	char *log_level = config_get_required(config, "LOG_LEVEL");

	logger = log_create("swap.log", "SWAP", true, log_level_from_string(log_level));
	if (logger == NULL)
	{
		config_destroy(config);
		return EXIT_FAILURE;
	}

	char *ip_memory = config_get_required(config, "IP_KERNEL_MEMORY");
	char *puerto_memory = config_get_required(config, "PORT_KERNEL_MEMORY");

	log_info(logger, "Archivo de configuración leído correctamente");
	log_info(logger, "IP: %s", ip_memory);
	log_info(logger, "PORT_KERNEL_MEMORY: %s", puerto_memory);

	int socket_kernel = crear_conexion(ip_memory, puerto_memory);

	if (socket_kernel == -1)
	{
		log_error(logger, "No se pudo conectar a Kernel Memory");
		config_destroy(config);
		log_destroy(logger);
		return EXIT_FAILURE;
	}
	else
	{
		log_info(logger, "## Conectado a Kernel Memory");
		if (realizar_handshake_cliente(socket_kernel) == -1)
		{
			close(socket_kernel);
			config_destroy(config);
			log_destroy(logger);
			return EXIT_FAILURE;
		}
	}

	close(socket_kernel);

	config_destroy(config);
	log_destroy(logger);

	return 0;
}