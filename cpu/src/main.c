#include "main.h"

char *get_required_property(t_config *config, t_log *logger, const char *key)
{
    if (!config_has_property(config, key))
    {
        log_error(logger, "No se encontro la propiedad %s en el archivo cpu.config", key);
        abort();
    }
    return config_get_string_value(config, key);
}

void *conectar_sock_thread(void *fd_sock_ptr)
{
    int fd_sock = *(int *)fd_sock_ptr;

    t_log *logger = log_create("cpu.log", "cpu", true, LOG_LEVEL_INFO);

    log_info(logger, "## Conectado ");
    size_t bytes;

    int32_t handshake = 1;
    int32_t result;

    bytes = send(fd_sock, &handshake, sizeof(int32_t), 0);
    if (bytes <= 0)
    {
        log_error(logger, "Error al enviar handshake a Kernel Memory");
        return NULL;
    }

    bytes = recv(fd_sock, &result, sizeof(int32_t), MSG_WAITALL);
    if (bytes <= 0)
    {
        log_error(logger, "Error al recibir respuesta de handshake de Kernel Memory (broken pipe)");
        return NULL;
    }

    if (result == 0)
    {
        // Handshake OK (resultOk = 0)
        log_info(logger, "Handshake exitoso con Kernel Memory");
    }
    else
    {
        // Handshake ERROR (resultError = -1)
        log_error(logger, "Error en el handshake con Kernel Memory");
        return NULL;
    }

    close(fd_sock);
}

int main(int argc, char *argv[])
{
    // Definir logger y validarlo
    t_log *logger = log_create("cpu.log", "cpu", true, LOG_LEVEL_INFO);
    if (logger == NULL)
    {
        abort();
    }

    // Definir config y validarlo
    t_config *configuracion = config_create("cpu.config");
    if (configuracion == NULL)
    {
        abort();
    }

    // Declarar variables para conectarse a Kernel Scheduler, Kernel Memory y Memory Stick(s)
    int
        fd_sock_scheduler,
        fd_sock_memory,
        fd_sock_stick;
    char
        *puerto_scheduler,
        *puerto_memory,
        *puerto_stick,
        *ip_scheduler,
        *ip_memory,
        *ip_stick;

    // Validar y obtener puertos e ips desde el config
    ip_scheduler = get_required_property(configuracion, logger, "IP_KERNEL_SCHEDULER");
    ip_memory = get_required_property(configuracion, logger, "IP_KERNEL_MEMORY");
    ip_stick = get_required_property(configuracion, logger, "IP_MEMORY_STICK");
    puerto_scheduler = get_required_property(configuracion, logger, "PORT_KERNEL_SCHEDULER");
    puerto_memory = get_required_property(configuracion, logger, "PORT_KERNEL_MEMORY");
    puerto_stick = get_required_property(configuracion, logger, "PORT_MEMORY_STICK");

    // Definir hilos y args para conectarse a cada socket
    pthread_t thread_scheduler, thread_memory, thread_stick;

    fd_sock_scheduler = crear_conexion(ip_scheduler, puerto_scheduler);
    fd_sock_memory = crear_conexion(ip_memory, puerto_memory);
    fd_sock_stick = crear_conexion(ip_stick, puerto_stick);

    // Pasarle las funciones a los hilos y ejecutarlos
    pthread_create(&thread_scheduler, NULL, conectar_sock_thread, &fd_sock_scheduler);
    pthread_detach(thread_scheduler);

    pthread_create(&thread_memory, NULL, conectar_sock_thread, &fd_sock_memory);
    pthread_detach(thread_memory);

    pthread_create(&thread_stick, NULL, conectar_sock_thread, &fd_sock_stick);
    pthread_detach(thread_stick);

    while (1)
    {
    }

    return EXIT_SUCCESS;
}
