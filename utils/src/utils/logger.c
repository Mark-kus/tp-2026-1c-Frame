#include "logger.h"

t_log* iniciar_logger(char* nombre_archivo, char* nombre_modulo)
{
	t_log* nuevo_logger;
	nuevo_logger = log_create(nombre_archivo, nombre_modulo, true, LOG_LEVEL_INFO);
	return nuevo_logger;
}

t_config* iniciar_config(char* fConfig)
{
	t_config* nuevo_config;
	nuevo_config = config_create (fConfig);
	return nuevo_config;   
}