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
    int jid_actual;
    pthread_mutex_t mutex_envio; //para que se envie solo un paquete a la vez
    bool ejecutando_activamente;  //true solo mientras hay ciclo de instrucciones corriendo de verdad
} t_core;

typedef struct Storage{
    int socket;
} t_storage;

typedef enum{
    FIFO = 1000,
    ROUND_ROBIN = 1001,
    HRRN = 1002,
} t_algoritmo_planificacion;


typedef struct {
    uint32_t pc;
    uint32_t p0, p1, p2, p3, p4, p5;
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


// Variables globales
extern t_log* loggerStorage; // Logger del proceso storage.
extern t_configuracion* configuracionStorage; // Configuracion del proceso storage.
extern t_log* logger_debug; // Logger para debug.}
extern t_dictionary* diccionario_job;
extern t_estados* estados;
extern t_list* lista_cores; // Lista de CPUs conectadas al planificador.
extern t_storage* storage; // Estructura para la conexión con storage.
extern int proximo_jid; // Variable para asignar el próximo PID disponible.

//semaforos
extern sem_t sem_planificador_listo; //semaforo para indicar que el planificador corto plazo leyo el algoritmo de planificacion y esta listo
extern sem_t sem_cores_libres; // Semáforo para indicar la cantidad de cores libres
extern sem_t sem_ready; // Semáforo para indicar la cantidad de procesos en READY
extern sem_t sem_new; // Semáforo para indicar la cantidad de procesos en NEW
extern sem_t sem_multiprogramacion;//semaforo que indica que se cargo el grado de multiprogramacion
extern pthread_mutex_t mutex_estados; // Mutex para proteger el acceso a la lista de estados
extern pthread_mutex_t mutex_placa; // Mutex para proteger la comunicacion con Placa


#endif /* STRUCTURESPLANIFICADOR_H_ */
