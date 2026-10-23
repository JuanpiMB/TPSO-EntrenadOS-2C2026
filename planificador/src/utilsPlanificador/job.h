#ifndef JOB_H_
#define JOB_H_

#include <stdint.h>
#include <utils/utils.h>
#include <utilsPlanificador/structuresPlanificador.h>
#include <utils/tiempo.h>

uint32_t siguiente_jid();
const char* estado_str(t_estado_job estado);
void cambiar_estado_lock(t_job* job, t_estado_job nuevo);
void placa_solicitar(op_code op, uint32_t jid, char* path, int tamanio);
t_job* crear_job(char* path);
void loguear_fin_job(t_job* job, const char* motivo);
t_job* buscar_job_por_id(int job_id);
void escribir_memoria_job(char* texto, int direccion_fisica);

#endif /* JOB_H_ */