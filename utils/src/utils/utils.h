// ----- Utils TP 1C2026 - Juanpi y Coni -----

#ifndef UTILS_UTILS_H_
#define UTILS_UTILS_H_

// Librerías estándar de C
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <stdbool.h>

// Librerías de sockets
#include <netdb.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>

// Librerias de commons
#include <commons/log.h>
#include <commons/collections/list.h>
#include <commons/string.h>
#include <commons/config.h>
#include <commons/bitarray.h>
#include <commons/temporal.h>
#include <commons/memory.h>
#include <commons/process.h>
#include <commons/collections/queue.h>
#include <commons/collections/dictionary.h>
#include <commons/txt.h>

// Librerias utiles
#include <string.h>
#include <errno.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <ctype.h>

// Include de semaforos y hilos
#include <pthread.h>
#include <semaphore.h>

// Estructuas de envio y recepción de datos

/**
 * @enum TipoDato
 * @brief Enumeración de los tipos de datos que se pueden enviar en un paquete.
 */
typedef enum {
    INT,
    UINT32,
    CHAR_PTR,
    UINT8,
    RAW_BUFFER,
} TipoDato;

typedef struct {
    size_t tam;
    void* buffer;
} t_raw_buffer;

/**
 * @struct CampoDato
 * @brief Estructura que representa un campo de un paquete.
 * @param dato Dato a enviar.
 * @param tipo Tipo de dato.
 * @param tamano Tamaño del dato.
 */
typedef struct {
    void* dato;
    TipoDato tipo;
    size_t tamano;
} CampoDato;

/**
 * @struct Paquete
 * @brief Estructura que representa un paquete.
 * @param campos Campos del paquete.
 * @param num_campos Número de campos del paquete.
 */
typedef struct {
    CampoDato* campos;
    size_t num_campos;
} Paquete;
    
typedef enum {
    NUEVA_IO,
    NUEVA_CPU,
    NUEVA_MEMORY_STICK,
    NUEVA_SWAP,
    NUEVA_KERNEL_SCHEDULER,
    NUEVA_KERNEL_MEMORY,
} TipoConexion;

typedef enum {
    IO_STDIN,
    IO_STDOUT,
    IO_SLEEP,
} TipoIO;

typedef enum {
    ENVIO_PCB,
    INTERRUPCION,
    CPU_CREAR_PROCESO,
} ComKernelCpu;

typedef enum {
    CREAR_PROCESO,
    PONER_SWAP,
    SACAR_SWAP,
    AMPLIACION_TAM,
    DESCONEXION_MEMORY_STICK,
    PEDIDO_LECTURA_IO,
    PEDIDO_ESCRITURA_IO,
    COMPACTACION,
    CREAR_SEGMENTO,
    ELIMINAR_SEGMENTO,
    ELIMINAR_PROCESO,
    FIN_COMPACTACION,
    CONFIRMACION_CREAR_PROCESO,
    RESPUESTA_LECTURA_IO,
    RESPUESTA_ESCRITURA_IO,
    ASIGNACION_SEGMENTO,
} ComSchedulerKernelMemory;

typedef enum {
    PEDIDO_INSTRUCCION,
    PEDIDO_CONTEXTO,
    ACTUALIZAR_CONTEXTO,
    PEDIDO_DATOS_SEGMENTO,
    DEVOLVER_DATOS_SEGMENTO,
    ENVIAR_LISTA_STICKS,
    AVISO_NUEVA_MEMORY_STICK,
    ENVIAR_TAM_MAX_SEGMENTO,
    ERROR_CPU,
    ERROR_SCHEDULER,
    PEDIDO_TRADUCCION_LOGICA,
} ComCpuMemory;

typedef enum {
    ENVIO_TAM,
    ESCRIBIR_EN_MEMORIA,
    LEER_DE_MEMORIA_IO,
    LEER_DE_MEMORIA_SWAP,
    LEER_DE_MEMORIA_CPU,
    CONFIRMACION_ESCRITURA,
    CONFIRMACION_LECTURA_CPU,
    LEER_DE_MEMORIA_COMPACTACION,
} ComStickMemoryCPU;

typedef enum {
    PEDIDO_LECTURA_SWAP,
    PEDIDO_ESCRITURA_SWAP,
    ENVIO_TAM_SWAP,
} ComMemorySwap;

typedef enum {
    FIN_SLEEP,
    FIN_STDIN,
    FIN_STDOUT,
} ComSchedulerIO;

typedef struct {
    uint32_t pc;

    uint8_t ax, bx, cx, dx;

    uint32_t eax, ebx, ecx, edx;

    uint32_t si, di;

} t_registros;

typedef struct {
    int numero_segmento;
    int desplazamiento;
} t_direccion_logica;

typedef enum {
    SYSCALL_MUTEX_CREATE = 100,
    SYSCALL_MUTEX_LOCK,
    SYSCALL_MUTEX_UNLOCK,
    SYSCALL_MEM_ALLOC,
    SYSCALL_MEM_FREE,
    SYSCALL_SLEEP,
    SYSCALL_STDOUT,
    SYSCALL_STDIN,
    SYSCALL_INIT_PROC,
    SYSCALL_EXIT,
} CodigoSyscall;                    //offset para no confundir con otros enums

typedef enum {
    MOTIVO_EXIT = 200,
    MOTIVO_SYSCALL,        // bloqueante: el scheduler ya recibió la syscall aparte
    MOTIVO_INTERRUPCION,   // fin de quantum, vuelve a READY
    MOTIVO_SEG_FAULT,      // para la MMU
    MOTIVO_DESALOJO_POR_PRIORIDAD,
    MOTIVO_COMPACTACION,
} MotivoDesalojo;          //offset para no confundir con otros enums

typedef enum {
    INTRP_QUANTUM = 300,
    INTRP_PRIORIDAD,
    INTRP_FINALIZACION,
} MotivoInterrupcion;          //offset para no confundir con otros enums

// Funciones de conexión

/**
 * @brief Inicia un servidor en el puerto especificado.
 * @param logger Logger para registrar eventos.
 * @param puerto Puerto en el que se iniciará el servidor.
 * @return Descriptor del socket del servidor o -1 en caso de error.
 */
int iniciar_servidor(t_log* logger, char* puerto);

/**
 * @brief Crea una conexión a un servidor en la IP y puerto especificados.
 * @param ip Dirección IP del servidor.
 * @param puerto Puerto del servidor.
 * @param logger Logger para registrar eventos.
 * @return Descriptor del socket del cliente o -1 en caso de error.
 */
int crear_conexion(char* ip, char* puerto, t_log* logger);

/**
 * @brief Libera la conexión de un cliente cerrando el socket.
 * @param socket_cliente Descriptor del socket del cliente a cerrar.
 */
void liberar_conexion(int socket_cliente);

/**
 * @brief Libera el socket del servidor cerrándolo.
 * @param socket_servidor Descriptor del socket del servidor a cerrar.
 */
void liberar_servidor(int socket_servidor);

/**
 * @brief Espera a que un cliente se conecte al servidor.
 * @param socket_servidor Descriptor del socket del servidor.
 * @param logger Logger para registrar eventos.
 * @return Descriptor del socket del cliente conectado o -1 en caso de error.
 */
int esperar_cliente(int socket_servidor, t_log* logger);

// Funciones de envío y recepción

/**
 * @brief Serializa un paquete en un buffer de bytes.
 * @param paquete Paquete a serializar.
 * @param tamano_buffer Puntero donde se almacenará el tamaño del buffer resultante.
 * @return Buffer de bytes con el paquete serializado.
 */
uint8_t* serializar_paquete(const Paquete* paquete, size_t* tamano_buffer, t_log* logger);

/**
 * @brief Deserializa un buffer de bytes en un paquete.
 * @param buffer Buffer de bytes a deserializar.
 * @param tamano_buffer Tamaño del buffer.
 * @param paquete Paquete donde se almacenará el resultado de la deserialización.
 */
void deserializar_paquete(const uint8_t* buffer, size_t tamano_buffer, Paquete* paquete);

/**
 * @brief Envía datos a través de un socket.
 * @param socket_fd Descriptor del socket.
 * @param buffer Buffer con los datos a enviar.
 * @param tamano_buffer Tamaño del buffer.
 */
void enviar_datos(int socket_fd, uint8_t* buffer, size_t tamano_buffer);

/**
 * @brief Recibe datos de un socket y los deserializa en un paquete.
 * @param sockfd Descriptor del socket.
 * @param logger Logger para registrar eventos.
 * @return Puntero al paquete recibido o NULL en caso de error.
 */
Paquete* recibir_datos(int sockfd, t_log* logger);

/**
 * @brief Crea un paquete a partir de listas de datos y tipos.
 * @param datos Lista de datos a incluir en el paquete.
 * @param tipos Lista de tipos correspondientes a cada dato.
 * @return Puntero al paquete creado.
 */
Paquete* crear_paquete(t_list* datos, t_list* tipos);

/**
 * @brief Envía un paquete a través de un socket.
 * @param socket Descriptor del socket.
 * @param logger Logger para registrar eventos.
 * @param datos Lista de datos a enviar.
 * @param tipos Lista de tipos correspondientes a cada dato.
 * @return true si el envío fue exitoso, false en caso contrario.
 */
bool enviar_paquete(int socket, t_log* logger, t_list* datos, t_list* tipos);

/**
 * @brief Libera la memoria utilizada por un paquete.
 * @param paquete Paquete a eliminar.
 */
void eliminar_paquete(Paquete* paquete);

void enviar_identificacion_modulo(int socket, TipoConexion tipo, t_log* logger, void* dato_adicional);


#endif