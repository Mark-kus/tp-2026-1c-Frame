#include "main.h"

// Definir logger como variable global
t_log *logger;

int main(int argc, char *argv[])
{

	int socket_kernel;
	char *ip_memory;
	char *puerto_memory;

	// Leer el archivo de configuración del kernel memory
	logger = log_create("swap.log", "SWAP", true, LOG_LEVEL_INFO);
	if (logger == NULL)
	{
		return EXIT_FAILURE;
	}

	// Leer el archivo de configuración del kernel memory
	t_config *config = config_create("swap.config");

	if (config == NULL)
	{
		log_error(logger, "No se pudo leer el archivo de configuración del kernel_memory");
		log_destroy(logger);
		return EXIT_FAILURE;
	}
	else
	{
		ip_memory = config_get_required(config, "IP_KERNEL_MEMORY");
		puerto_memory = config_get_required(config, "PORT_KERNEL_MEMORY");

		log_info(logger, "Archivo de configuración leído correctamente");
		log_info(logger, "IP: %s", ip_memory);
		log_info(logger, "PORT_KERNEL_MEMORY: %s", puerto_memory);
	}

	socket_kernel = crear_conexion(ip_memory, puerto_memory);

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