#ifndef CORE_HANDLER_H
#define CORE_HANDLER_H

#include <utilsPlanificador/structuresPlanificador.h>
#include <utilsPlanificador/job.h>
#include <planificador.h>

static void atender_core(t_core* core);
static void procesar_devolucion(t_core* core, t_list* args);
static void procesar_init_job(t_core* core, t_list* args);
static void desconectar_core(t_core* core);

void* atender_cliente(void* arg);


#endif /*CORE_HANDLER_H*/