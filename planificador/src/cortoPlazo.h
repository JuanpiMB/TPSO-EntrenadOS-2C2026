#ifndef CORTOPLAZO_H_
#define CORTOPLAZO_H_

#include <utils/conexiones.h>
#include <utils/paquete.h>
#include <utilsPlanificador/configPlanificador.h>
#include <utilsPlanificador/structuresPlanificador.h>
#include <utils/tiempo.h>
#include <utilsPlanificador/job.h>
#include <utils/utils.h>

void cancelar_timer_quantum(t_core* core);

void* hilo_planificador_corto_plazo(void* args);

int identificar_algoritmo_planificacion(char* algoritmo_planificacion);

pthread_t iniciar_hilo_planificador_corto_plazo();

t_core* obtener_core_por_id(int id);

void enviar_interrupcion(int socket_cpu, int jid, int motivo);

int cantidad_colas (t_list* algoritmos_colas);

void encolar_en_ready(t_job* job);

void encolar_en_ready_al_principio(t_job* job);

t_job* buscar_job_activo(int jid);

void reubicar_por_estimacion();

t_core* buscar_core_menor_prioridad();

#endif /* CORTOPLAZO_H_ */