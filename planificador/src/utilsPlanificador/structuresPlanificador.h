#ifndef STRUCTURESPLANIFICADOR_H_
#define STRUCTURESPLANIFICADOR_H_

#include <stdint.h>
 
#include <utils/conexiones.h>
#include <utils/paquete.h>
#include <utilsPlanificador/configPlanificador.h>
#include <commons/collections/dictionary.h>
#include <semaphore.h>
#include <pthread.h>
#include <stdbool.h>
#include <commons/log.h>
#include <commons/collections/list.h>
#include <commons/collections/queue.h>
#include <commons/string.h>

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

typedef struct {
    uint32_t PC;
    uint32_t P0;
    uint32_t P1;
    uint32_t P2;
    uint32_t P3;
    uint32_t P4;
    uint32_t P5;
    uint32_t AX;
    uint32_t BX;
    uint32_t CX;
    uint32_t DX;
    uint32_t E1;
    uint32_t E2;
    uint32_t E3;
} t_registros;

typedef struct CONFIGURACION{
    char* puerto_escucha;
    char* ip_storage;
    char* puerto_storage;
    char* planification_algorithm;
    int rr_quantum;
    bool queue_preemption;
    t_log_level log_level;
} t_configuracion;

typedef struct Storage {
    int socket;
} t_storage;

typedef struct Placa {
    int socket;
} t_placa;

typedef enum {
    ALG_FIFO = 1000,
    ALG_ROUND_ROBIN = 1001,
    ALG_HRRN = 1002,
} t_algoritmo_planificacion;

typedef enum {
    JOB_NEW,
    JOB_READY,
    JOB_EXEC,
    JOB_BLOCK,
    JOB_EXIT,
} t_estado_job;

typedef struct {
    uint32_t direccion;
    uint32_t tamanio;
} t_asignacion_plan;

typedef struct Job {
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
    uint32_t nro_despacho;
    int64_t  ultimo_cambio_estado;   // para acumular tiempos en NEW y READY
    uint32_t max_memoria_dinamica;
    uint32_t memoria_dinamica_actual;
    t_list* asignaciones_memoria;
} t_job;

typedef struct Tramo {
    uint32_t direccion_fisica;
    uint32_t tamano;
} t_tramo;

typedef struct Servicio {
    char* nombre_archivo;//solo para loader; labeler y logger NULL
    uint32_t jid;
    uint32_t tamano_total;
    t_list* tramos;
} t_servicio;

typedef struct colaBloqueante {
    t_queue* cola;
    sem_t sem_cola;
    pthread_mutex_t mutex_cola;
} t_cola_bloqueante;

typedef struct core {
    int socket; // aca recibe las devoluciones y syscalls
    int identificador;
    int socket_interrupt; // es -1 hasta que recibe el segundo handsshake
    bool ocupado;
    t_job* job_actual;  // es NULL si esta libre
    bool ejecutando_activamente;  //true solo mientras hay ciclo de instrucciones corriendo de verdad
    void* peticion_pendiente; //se puede usar para servicios o para peticiones de storage. peticion a encolar una vez que se recibe del core los registros
    t_cola_bloqueante* cola_pendiente; //la cola donde ira el servicio pendiente
    void (*destructor_pendiente)(void*); //tipo de destructor que se usa para el pendiente y la cola de pendientes
} t_core;

typedef struct Quantum {
    t_core* core;
    uint32_t jid;
    uint32_t despacho;
} t_quantum;

typedef struct PeticionStorage {
    op_code op;
    char* nombre_checkpoint;//solo para loader; labeler y logger NULL
    uint32_t jid;
    uint32_t tamano_total;
    t_list* tramos;//en delete es NULL
} t_peticion_storage;


// Variables globales
extern t_log* logger_debug; // Logger para debug.
extern t_dictionary* diccionario_job;
extern t_list* lista_cores; // Lista de CPUs conectadas al planificador.
extern t_storage* storage; // Estructura para la conexión con storage.
extern t_placa* placa; // Estructura para la conexión con placa.
extern int proximo_jid; // Variable para asignar el próximo JID disponible.
extern t_list* colas[5]; //Lista de colas de estados
extern t_cola_bloqueante cola_loader; //Cola del servicio loader
extern t_cola_bloqueante cola_labeler; //Cola del servicio labeler
extern t_cola_bloqueante cola_logger; //Cola del servicio logger
extern t_cola_bloqueante cola_storage; //Cola de peticiones de storage

//semaforos
extern sem_t sem_planificador_listo; //semaforo para indicar que el planificador corto plazo leyo el algoritmo de planificacion y esta listo
extern sem_t sem_cores_libres; // Semáforo para indicar la cantidad de cores libres
extern sem_t sem_ready; // Semáforo para indicar la cantidad de procesos en READY
extern sem_t sem_new; // Semáforo para indicar la cantidad de procesos en NEW
extern sem_t sem_multiprogramacion;//semaforo que indica los lugares libres para que un job pase de NEW a READY
extern pthread_mutex_t mutex_estados; // Mutex para proteger el acceso a la lista de estados
extern pthread_mutex_t mutex_placa; // Mutex para proteger la comunicacion con Placa
extern pthread_mutex_t mutex_storage; // Mutex para proteger la comunicacion con Storage
extern pthread_mutex_t mutex_jid; // Mutex para proteger el proximo job id

#endif /* STRUCTURESPLANIFICADOR_H_ */
