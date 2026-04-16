#include "main.h"

int main(int argc, char* argv[]) {
     t_log* logger_cpu = log_create("cpu.log","IO",true,LOG_LEVEL_INFO);
    
    int conexion_cpu;
    char *puerto,*ip;
    t_config* configuracion_cpu;

    configuracion_cpu = config_create("cpu.config");
    if (configuracion_cpu == NULL){
        abort();
    }

    ip = config_get_string_value(configuracion_cpu,"IP");
    puerto = config_get_string_value(configuracion_cpu,"PUERTO");

    log_info(logger_cpu,"IP: %s",ip);
    log_info(logger_cpu,"Puerto: %s",puerto);

    conexion_cpu = crear_conexion(ip,puerto);
    if(conexion_cpu == -1){
        log_error(logger_cpu,"## Falló la conexión con Kernel Scheduler"); //Consultar por el uso de perror para manejo de errores
    }else{
        log_info(logger_cpu,"## Conectado a Kernel Scheduler");
    }
    return 0;
}
