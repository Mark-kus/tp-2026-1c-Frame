#ifndef LOGGER_H_
#define LOGGER_H_

#include<stdio.h>
#include<stdlib.h>
#include<commons/log.h>
#include<commons/string.h>
#include<commons/config.h>

#include "conexiones.h"

t_log* iniciar_logger(char*, char*);
t_config* iniciar_config(char*);

#endif