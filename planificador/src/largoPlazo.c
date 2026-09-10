#include "largoPlazo.h"

void* hilo_planificador_largo_plazo(void* args);

bool enviar_pcb_a_memoria(t_pcb* pcb, int socket_fd, t_log* logger);

pthread_t iniciar_hilo_planificador_largo_plazo();

void avisar_a_memoria_sacar_memoria(t_pcb* pcb);