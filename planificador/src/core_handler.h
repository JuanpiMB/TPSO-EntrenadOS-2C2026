#ifndef CORE_HANDLER_H
#define CORE_HANDLER_H

#include <utilsPlanificador/structuresPlanificador.h>
#include <utilsPlanificador/job.h>
#include <planificador.h>
#include <servicios.h>
#include <utilsPlanificador/manejoColas.h>

void* atender_cliente(void* arg);

#endif /*CORE_HANDLER_H*/