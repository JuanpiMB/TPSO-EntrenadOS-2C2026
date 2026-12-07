#ifndef PLANIFICADOR_H_
#define PLANIFICADOR_H_

#include <pthread.h>
#include <semaphore.h>
#include <stdbool.h>
#include "main.h"
#include "utilsPlanificador/structuresPlanificador.h"
#include "cortoPlazo.h"
#include "largoPlazo.h"
#include <utilsPlanificador/manejoColas.h>

void iniciar_planificador(void);
void iniciar_planificador(void);
void destruir_planificador(void);


#endif /*PLANIFICADOR_H_*/ 