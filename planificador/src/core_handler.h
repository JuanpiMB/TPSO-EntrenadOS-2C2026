#ifndef CORE_HANDLER_H
#define CORE_HANDLER_H

#include <utilsPlanificador/structuresPlanificador.h>
#include <utilsPlanificador/job.h>
#include <planificador.h>
#include <servicios.h>
#include <utilsPlanificador/manejoColas.h>

void* atender_cliente(void* arg);
bool enviar_operacion_checkpoint_storage(op_code op, char* nombre_checkpoint, t_list* tramos, uint32_t job_id);
bool enviar_eliminar_checkpoint_storage(char* nombre_checkpoint, uint32_t job_id);

#endif /*CORE_HANDLER_H*/