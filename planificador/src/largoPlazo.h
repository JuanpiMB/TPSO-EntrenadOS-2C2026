#ifndef LARGOPLAZO_H_
#define LARGOPLAZO_H_
 
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
 
#include <utils/conexiones.h>
#include <utils/paquete.h>
#include <utilsPlanificador/configPlanificador.h>

void* hilo_planificador_largo_plazo(void* args);

bool enviar_pcb_a_memoria( t_pcb* pcb, int socket_fd, t_log* logger);

pthread_t iniciar_hilo_planificador_largo_plazo();

void avisar_a_memoria_sacar_memoria(t_pcb* pcb);
 
#endif /* LARGOPLAZO_H_ */