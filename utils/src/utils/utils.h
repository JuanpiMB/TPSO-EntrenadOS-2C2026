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

#endif