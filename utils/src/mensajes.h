#ifndef SERVER_H_
#define SERVER_H_

#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>
#include <netdb.h>
#include <commons/log.h>
#include <commons/collections/list.h>
#include <string.h>
#include <assert.h>
#include <structs.h>

// Logger externo que debe estar definido en cada módulo
extern t_log *logger;

/**
 * Descripcion: Recibe (bloqueante, MSG_WAITALL) el código de operación de 4 bytes que
 * encabeza un paquete entrante por el socket dado.
 * @param socket_cliente File descriptor del socket desde donde recibir.
 * @return Código de operación recibido (como int), o -1 si no se pudo recibir.
 */
int recibir_operacion(int socket_cliente);

/**
 * Descripcion: Recibe el tamaño del buffer y luego su contenido desde el socket dado,
 * reservando memoria dinámica para almacenarlo. Si el tamaño recibido es 0, reserva 1 byte.
 * @param size Puntero donde se escribe el tamaño (en bytes) del buffer recibido.
 * @param socket_cliente File descriptor del socket desde donde recibir.
 * @return Puntero a la memoria reservada con el contenido del buffer, o NULL si ocurrió un error de recepción o de reserva de memoria.
 */
void *recibir_buffer(uint32_t *size, int socket_cliente);

/**
 * Descripcion: Reserva y arma un t_paquete vacío (buffer con size 0 y stream NULL) con el
 * código de operación indicado.
 * @param codigo_operacion Código de operación a asignar al paquete creado.
 * @return Puntero al paquete creado, o NULL si falló la reserva de memoria.
 */
t_paquete* crear_paquete(op_code codigo_operacion);

/**
 * Descripcion: Recibe un paquete completo desde el socket: primero el código de operación
 * y luego el buffer (tamaño + contenido), armando y devolviendo la estructura t_paquete.
 * @param socket File descriptor del socket desde donde recibir.
 * @return Puntero al paquete recibido, o NULL si ocurrió un error en cualquier etapa de la recepción.
 */
t_paquete* recibir_paquete_socket(int socket);

/**
 * Descripcion: Serializa un paquete (código de operación + tamaño de buffer + contenido)
 * en un único bloque de memoria y lo envía completo por el socket dado.
 * @param socket File descriptor del socket por donde enviar.
 * @param paquete Paquete a enviar.
 * @return Cantidad de bytes enviados, o -1 si ocurrió un error de envío.
 */
int enviar_paquete(int socket, t_paquete* paquete);

/**
 * Descripcion: Libera la memoria de un paquete: su stream, su buffer y el paquete en sí.
 * No hace nada si el paquete recibido es NULL.
 * @param paquete Paquete a liberar.
 * @return No retorna valor (void).
 */
void eliminar_paquete(t_paquete* paquete);

// Helpers de conveniencia
/**
 * Descripcion: Crea un paquete con el código de operación indicado, asignándole directamente
 * el stream recibido como contenido del buffer (toma ownership de `stream`, no lo copia).
 * @param codigo_operacion Código de operación a asignar al paquete creado.
 * @param stream Puntero al contenido del buffer; el paquete toma posesión de esta memoria.
 * @param size Tamaño en bytes del stream.
 * @return Puntero al paquete creado, o NULL si falló la reserva de memoria.
 */
t_paquete* crear_paquete_con_stream(op_code codigo_operacion, void* stream, uint32_t size);

/**
 * Descripcion: Crea un paquete a partir del stream dado, lo envía por el socket y luego
 * lo elimina; toma ownership de `stream` y lo libera en todos los casos (éxito o error).
 * @param socket File descriptor del socket por donde enviar.
 * @param codigo_operacion Código de operación a enviar.
 * @param stream Puntero al contenido a enviar; se libera como parte de esta operación.
 * @param size Tamaño en bytes del stream.
 * @return Cantidad de bytes enviados (según enviar_paquete), o -1 si no se pudo crear el paquete o falló el envío.
 */
int enviar_y_eliminar_paquete(int socket, op_code codigo_operacion, void* stream, uint32_t size);


#endif