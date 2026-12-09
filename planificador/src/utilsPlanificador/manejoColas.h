#ifndef MANEJOCOLAS_H
#define MANEJOCOLAS_H

#include <utilsPlanificador/structuresPlanificador.h>
#include <utilsPlanificador/job.h>
#include <planificador.h>
#include <readline/readline.h>


void cola_bloq_inicializar(t_cola_bloqueante* cola_bloqueante);
void cola_bloq_encolar(t_cola_bloqueante* cola_bloqueante, void* elem);
void* cola_bloq_desencolar(t_cola_bloqueante* cola_bloqueante);
void cola_bloq_destruir(t_cola_bloqueante* cola_bloqueante);
void finalizar_cola_bloq(const char* nombre_cola, uint32_t jid);
void colas_bloq_destruir_estatica(t_cola_bloqueante* cola_bloqueante, void (*destructor_elem)(void*));

#endif /*MANEJOCOLAS_H*/