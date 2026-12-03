#ifndef CICLO_H_
#define CICLO_H_
 
#include <commons/log.h>
#include "registros.h"
 
// serializa el contexto y lo manda con el JID y motivo al planni
void devolver_job(int socketPlan, t_registros_core* regs, uint32_t jid, int motivo);
 
//carrga el contexto recibido del plani en el struct de registros
void cargar_contexto(t_registros_core* regs, void* buffer, int* desp);
 
//espera JID+contexto del plani ejecuta y devuelve
<<<<<<< HEAD
void iniciar_ejecucion(int socketPlan, int socketPlaca, int socketInterrupt, t_log* logger);
=======
void iniciar_ejecucion(int socketPlan, int socketPlaca, int socketInt, t_log* logger);
>>>>>>> placa
 
#endif /* CICLO_H_ */