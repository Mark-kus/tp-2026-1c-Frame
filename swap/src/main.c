#include "main.h"

// Definir logger como variable global
t_log* logger;

int main(int argc, char* argv[]) {
    
    int socket_kernel;
	char* ip_memory;
	char* puerto_memory;

    // Leer el archivo de configuración del kernel memory
	logger = log_create("swap.log", "SWAP",true, LOG_LEVEL_INFO);

    // Leer el archivo de configuración del kernel memory
	t_config* config = config_create("swap.config");

    if (config == NULL) {
		log_error(logger, "No se pudo leer el archivo de configuración del kernel_memory");
	} else {
		ip_memory = config_get_string_value(config, "IP_KERNEL_MEMORY");
		puerto_memory = config_get_string_value(config, "PORT_KERNEL_MEMORY");

		log_info(logger, "Archivo de configuración leído correctamente");
		log_info(logger, "IP: %s", ip_memory);
		log_info(logger, "PORT_KERNEL_MEMORY: %s", puerto_memory);
	}

    socket_kernel = crear_conexion(ip_memory ,puerto_memory);

	if (socket_kernel == -1) {
		log_error(logger, "No se pudo conectar a Kernel Memory");
		return EXIT_FAILURE;
	} else {
		log_info(logger, "## Conectado a Kernel Memory");
		size_t bytes;

		int32_t handshake = 1;
		int32_t result;

		bytes = send(socket_kernel, &handshake, sizeof(int32_t), 0);
		if (bytes <= 0) {
			log_error(logger, "Error al enviar handshake a Kernel Memory");
			return EXIT_FAILURE;
		}

		bytes = recv(socket_kernel, &result, sizeof(int32_t), MSG_WAITALL);
		if (bytes <= 0) {
			log_error(logger, "Error al recibir respuesta de handshake de Kernel Memory (broken pipe)");
			return EXIT_FAILURE;
		}

		if (result == 0) {
			// Handshake OK (resultOk = 0)
			log_info(logger, "Handshake exitoso con Kernel Memory");
		} else {
			// Handshake ERROR (resultError = -1)
			log_error(logger, "Error en el handshake con Kernel Memory");
			return EXIT_FAILURE;
		}
	}

    config_destroy(config);
    log_destroy(logger);

    return 0;
}