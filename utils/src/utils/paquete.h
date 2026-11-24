#ifndef PAQUETE_H_
#define PAQUETE_H_
 
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <commons/collections/list.h>
#include <stdint.h>
 
// Aca les dejo los codigos de operacion para manejarnos bien entre los paquetes con los que se manejan entre cada modulo, seguramente mas adelante vayamos agregando
// por ahora puse los principales q fui viendo
 
typedef enum {
 
    // handshakes
    HANDSHAKE_CORE          = 1,
    HANDSHAKE_PLANIFICADOR  = 2,
    HANDSHAKE_OK            = 3,
    HANDSHAKE_ERROR         = 4,
    HANSHAKE_PLACA_CORE_INTERR = 5, // Core -> Planificador: id
    HANDSHAKE_CORE_INTERRUPT = 6,

    // Planificador -> Core 
    PLAN_CORE_ENVIAR_JOB    = 100,  // Planificador -> Core: JID + contexto
    CORE_PLAN_DEVOLVER_JOB  = 101,  // Core -> Planificador: JID + contexto + motivo
    PLAN_CORE_INTERRUPCION  = 102,  // Planificador -> Core: interrumpir quantum
    PLAN_EJECUTAR_JOB = 106, // Planificador -> Core: JID + registros
    RESPUESTA_OK = 107, // respuesta generica para indicar que todo salio bien, sin datos extra
    //RETORNO_DIRECCION = 108, //respuesta de la memoria asignada con alloc
    RESPUESTA_ERROR = 109, //respuesta generica de error
 
    PLAN_CORE_SYSCALL_OK     = 103,  // Plan ->  Core: INIT_JOB / FREE terminaron bien
    PLAN_CORE_ALLOC_OK       = 104,  // Plan ->  Core: ALLOC OK + dirección logica (uint32_t)
    PLAN_CORE_JOB_FINALIZADO = 105,  // Plan ->  Core: el Job fue finalizado, abandonarlo

    // Syscalls Core -> Planificador
    SYSCALL_INIT_JOB            = 200,
    SYSCALL_EXIT                = 201,
    SYSCALL_ALLOC               = 202,
    SYSCALL_FREE                = 203,
    SYSCALL_LOAD_BATCH          = 204,
    SYSCALL_LABEL               = 205,
    SYSCALL_REPORT              = 206,
    SYSCALL_SAVE_CHECKPOINT     = 207,
    SYSCALL_LOAD_CHECKPOINT     = 208,
    SYSCALL_DELETE_CHECKPOINT   = 209,
 

 
    // Planificador  <-> Placa 
    PLAN_PLACA_CREAR_JOB        = 300,  // Planificador -> Placa: JID + path
    PLAN_PLACA_FINALIZAR_JOB    = 301,  // Planificador -> Placa: JID
    PLAN_PLACA_CARGAR_PAGINA    = 302,  // Planificador -> Placa: JID + nro_pagina
    PLAN_PLACA_ASIGNAR_ESPACIO  = 303,  // Placa -> Planificador: JID + Tamaño
    PLAN_PLACA_DESLOCK_PAGINAS  = 304,  // Planificador -> Placa: JID
    PLAN_PLACA_LEER             = 305,  // Planificador -> Placa: JID + dir_fisica + tamaño
    PLAN_PLACA_ESCRIBIR         = 306,  // Planificador -> Placa: JID + dir_fisica + datos
    PLACA_PLAN_RESPUESTA_OK     = 307,
    PLACA_PLAN_RESPUESTA_DATOS  = 308,  // Ej: DL donde empieza el espacio asignado
    PLACA_PLAN_SIN_ESPACIO      = 309,  // Placa -> Planificador: no hay espacio en Offload
    PLAN_PLACA_LIBERAR_ESPACIO  = 310,  // Placa -> Planificador: JID + Direccion
    PLACA_PLAN_ERROR            = 311,   // Placa -> Planificador: error

    // Core <-> Placa S
    CORE_PLACA_FETCH            = 400,  // Core -> Placa: JID + PC
    PLACA_CORE_INSTRUCCION      = 401,  // Placa -> Core: string instrucción
    CORE_PLACA_OBTENER_MARCO    = 402,  // Core -> Placa: JID + nro_pagina
    PLACA_CORE_MARCO            = 403,  // Placa -> Core: nro_marco
    PLACA_CORE_PAGE_FAULT       = 404,  // Placa -> Core: page fault
    CORE_PLACA_LEER             = 405,  // Core -> Placa: JID + dir_fisica + tamaño
    PLACA_CORE_DATOS            = 406,  // Placa -> Core: bytes leídos
    CORE_PLACA_ESCRIBIR         = 407,  // Core -> Placa: JID + dir_fisica + datos
    PLACA_CORE_ESCRITURA_OK     = 408,
    CORE_PLACA_DESLOCK_PAGINAS  = 409,  // Core -> Placa: JID
    PLACA_CORE_ERROR            = 410,  // Placa -> Core: error al ejecutar
    PLACA_CORE_RESPUESTA_OK     = 411, 
 
    // Planificador <-> Storage 
    PLAN_STOR_GUARDAR_CHECKPOINT    = 500,  // Planificador -> Storage: nombre + datos
    PLAN_STOR_CARGAR_CHECKPOINT     = 501,  // Planificador -> Storage: nombre
    PLAN_STOR_ELIMINAR_CHECKPOINT   = 502,  // Planificador -> Storage: nombre
    STOR_PLAN_RESPUESTA_OK          = 503,
    STOR_PLAN_RESPUESTA_DATOS       = 504,
    STOR_PLAN_SIN_ESPACIO           = 505,
    STOR_PLAN_NO_EXISTE             = 506,
 
    // Motivos de devolución de Job
    MOTIVO_EXIT_JOB         = 600,
    MOTIVO_FIN_QUANTUM      = 601,
    MOTIVO_SYSCALL_BLOQ     = 602,
    MOTIVO_PAGE_FAULT       = 603,
    MOTIVO_DESCONEXION      = 604,
    MOTIVO_ERROR_ALLOC      = 605,
 
} op_code;
 
// estos son los structs base 
typedef struct Buffer {
    int   size;
    void* stream;
} t_buffer;
 
typedef struct Paquete {
    op_code   codigo_operacion;
    t_buffer* buffer;
} t_paquete;
 
// funciones 
t_paquete* crear_paquete(op_code codigo);
void       agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio);
void       enviar_paquete(t_paquete* paquete, int socket_cliente);
void       eliminar_paquete(t_paquete* paquete);
void*      serializar_paquete(t_paquete* paquete, int bytes);
t_list*    recibir_paquete(int socket_cliente);
void*      recibir_buffer(int* size, int socket_cliente);
void       crear_buffer(t_paquete* paquete);
int        recibir_operacion(int socket_client);
void       enviar_op(int socket, op_code op);
 
#endif /* PAQUETE_H_ */