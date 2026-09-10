#ifndef CORTOPLAZO_H_
#define CORTOPLAZO_H_
 
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
 
#include <utils/conexiones.h>
#include <utils/paquete.h>
#include <utilsPlanificador/configPlanificador.h>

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

void encolar_en_ready(t_pcb* pcb);

void encolar_en_ready_al_principio(t_pcb* pcb);

t_pcb* buscar_pcb_activo(int pid);

void reubicar_por_prioridad(t_pcb* pcb, int nueva_prioridad_efectiva);

t_core* buscar_core_menor_prioridad();

void evaluar_desalojo_prioridad_ready(t_pcb* nuevo);

void evaluar_desalojo_por_baja_prioridad_exec(t_pcb* pcb_bajado);
 
#endif /* CORTOPLAZO_H_ */