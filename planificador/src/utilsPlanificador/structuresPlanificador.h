#ifndef STRUCTURESPLANIFICADOR_H_
#define STRUCTURESPLANIFICADOR_H_

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
 
#include <utils/utils.h>
#include <utils/conexiones.h>
#include <utils/paquete.h>
#include <utilsPlanificador/configPlanificador.h>
#include <commons/collections/dictionary.h>



// Estructuras de datos

/**
 * Estructura que representa la configuracion del proceso Planificador.
 * Contiene el puerto de escucha, configuracion de fresh start,
 * punto de montaje, retardos y nivel de logueo.
 * 
 * puerto_escucha: Puerto en el que el planificador escucha conexiones.
 * fresh_start: Indica si se debe hacer un fresh start.
 * punto_montaje: Punto de montaje del sistema de archivos.
 * retardo_operacion: Retardo para operaciones generales.
 * retardo_acceso_bloque: Retardo para acceso a bloques.
 * log_level: Nivel de logueo.
 */
typedef struct CONFIGURACION{
    char* puerto_escucha;
    char* ip_storage;
    char* puerto_storage;
    char* planification_algorithm;
    int rr_quantum;
    bool queue_preemption;
    t_list* queues_algorithms;
    t_log_level log_level;
} t_configuracion;

typedef struct Core {
    int socket;
    int identificador;
    bool ocupado;
    int pid_actual;
    pthread_mutex_t mutex_envio;//para que se envie solo un paquete a la vez
    bool ejecutando_activamente;  // true solo mientras hay ciclo de instrucciones corriendo de verdad
} t_core;

typedef struct Storage{
    int socket;
} t_storage;

typedef struct {
    t_list* lista_new;
    t_list* lista_ready;
    t_list* lista_exec;
    t_list* lista_exit;
    t_list* lista_block;
} t_estados;

typedef enum{
    FIFO,
    ROUND_ROBIN,
    HRRN,
} t_algoritmo_planificacion;


typedef struct {
    uint32_t pc;
    uint32_t p[6];
    uint32_t ax, bx, cx, dx;
    uint32_t e1, e2, e3;
} t_registros;

typedef enum{
    NEW,
    READY,
    EXEC,
    BLOCK,
    EXIT,
} t_estado_job;


typedef struct {

    // Info para el job como tal
    uint32_t jid;
    t_estado_job estado;
    t_registros registros;
    char* path;

    // Datos para HRRN
    double estimacion_prox_rafaga;
    double ultima_rafaga;
    int64_t arribo;

    // Info para las metricas
    int64_t tiempo_inicio;
    int64_t tiempo_espera_ready;
    int64_t tiempo_espera_new;
    uint32_t cant_syscalls;
    uint32_t cant_page_faults;
    uint32_t cant_transiciones_ready_exec;
    int64_t  ultimo_cambio_estado;   // para acumular tiempos en NEW y READY
} t_job;

typedef struct {
    char* nombre;
    int pid_creador;          // solo informativo/logging, ya no restringe acceso
    int pid_propietario;      // -1 = libre
    t_queue* cola_bloqueados;  // t_pcb* en orden FIFO de solicitud
} t_mutex;

//extern t_cola_prioridades** colas_multinivel;
extern int cantidad_prioridades;

// Variables globales
extern t_log* logger; // Logger del proceso storage.
extern t_configuracion* configuracion; // Configuracion del proceso storage.
extern t_log* logger_debug; // Logger para debug.}
extern t_dictionary* diccionario_pcb;
extern t_estados* estados;
extern t_list* lista_cores; // Lista de CPUs conectadas al kernel.
extern t_kernel_memory* kernel_memory; // Estructura para la conexión con Kernel Memory.
extern int proximo_pid; // Variable para asignar el próximo PID disponible.
extern bool compactando;
extern int cpus_pendientes_compactacion;

//semaforos
extern sem_t sem_planificador_listo; //semaforo para indicar que el planificador corto plazo leyo el algoritmo de planificacion y esta listo
extern sem_t sem_cpus_libres; // Semáforo para indicar la cantidad de CPUs libres
extern sem_t sem_ready; // Semáforo para indicar la cantidad de procesos en READY
extern sem_t sem_new; // Semáforo para indicar la cantidad de procesos en NEW
extern sem_t sem_fin_compactacion;//semaforo que indica el fin de la compactacion
extern pthread_mutex_t mutex_ready; // Mutex para proteger el acceso a la lista de READY
extern pthread_mutex_t mutex_exec; // Mutex para proteger el acceso a la lista de EXEC
extern pthread_mutex_t mutex_cpus; // Mutex para proteger el acceso a la lista de CPUs
extern pthread_mutex_t mutex_new; // Mutex para proteger el acceso a la lista de NEW
extern pthread_mutex_t mutex_block; // Mutex para proteger el acceso a la lista de BLOCK
extern pthread_mutex_t mutex_pid; //mutex para indicar que se va a escribir el pid
extern pthread_mutex_t mutex_compactando;//mutex para proteger el bool de compactacion
extern pthread_mutex_t mutex_compactacion_pendiente;//mutex para proteger la cantidad de cpus pendientes de compactacion

#endif /* STRUCTURESPLANIFICADOR_H_ */
