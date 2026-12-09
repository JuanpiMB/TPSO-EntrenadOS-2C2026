#ifndef CORTOPLAZO_H_
#define CORTOPLAZO_H_

#include <utils/conexiones.h>
#include <utils/paquete.h>
#include <utilsPlanificador/configPlanificador.h>
#include <utilsPlanificador/structuresPlanificador.h>
#include <utils/tiempo.h>
#include <utilsPlanificador/job.h>

void cancelar_timer_quantum(t_core* core);

void* hilo_planificador_corto_plazo(void* args);

int identificar_algoritmo_planificacion(char* algoritmo_planificacion);

void enviar_interrupcion(int socket_cpu, int jid, int motivo);

void encolar_en_ready(t_job* job);

void encolar_en_ready_al_principio(t_job* job);

t_job* buscar_job_activo(int jid);

void reubicar_por_estimacion();

void actualizar_estimacion(t_job* job);

#endif /* CORTOPLAZO_H_ */