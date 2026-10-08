#ifndef CORTOPLAZO_H_
#define CORTOPLAZO_H_
 
#include <utils/conexiones.h>
#include <utils/paquete.h>
#include <utilsPlanificador/configPlanificador.h>
//#include <utils/utils.h>
#include <utilsPlanificador/structuresPlanificador.h>
#include <utils/tiempo.h>

static void quantum_expirado(t_core* core);

static void* timer_quantum_thread(void* arg) ;

static void iniciar_timer_quantum(t_core* core, int quantum_ms);

void cancelar_timer_quantum(t_core* core);

void* hilo_planificador_corto_plazo(void* args);

int identificar_algoritmo_planificacion(char* algoritmo_planificacion);

pthread_t iniciar_hilo_planificador_corto_plazo();

t_core* obtener_core_por_id(int id);

bool enviar_interrupcion(int identificador_cpu, int motivo);

t_core* obtener_core_libre();

int cantidad_colas (t_list* algoritmos_colas);

void encolar_en_ready(t_job* job);

void encolar_en_ready_al_principio(t_job* job);

t_job* buscar_job_activo(int jid);

void reubicar_por_estimacion();

t_core* buscar_core_menor_prioridad();
 
#endif /* CORTOPLAZO_H_ */



/*
#ifndef CORTOPLAZO_H_
#define CORTOPLAZO_H_

#include <utilsPlanificador/structuresPlanificador.h>

void* hilo_planificador_corto_plazo(void* args);
int identificar_algoritmo_planificacion(char* algoritmo_planificacion);

typedef struct{
    t_core* core;
    t_job* job;
    uint32_t despacho;
} t_quantum;


#endif /* CORTOPLAZO_H_ */
*/