#ifndef JOB_H_
#define JOB_H_

#include <stdint.h>
#include <utilsPlanificador/structuresPlanificador.h>
#include <utils/tiempo.h>

uint32_t siguiente_jid();
const char* estado_str(t_estado_job estado);
void cambiar_estado_locked(t_job* job, t_estado_job nuevo);
bool placa_solicitar(op_code op, uint32_t jid, char* path, int tamanio);
t_job* crear_job(char* path);
void loguear_fin_job(t_job* job, const char* motivo);
t_job* buscar_job_por_id(int job_id);
void escribir_memoria_job(char* texto, int direccion_fisica);
bool placa_solicitar_alloc(uint32_t job_id, int tamanio, uint32_t* direccion_retorno);
bool placa_solicitar_locked(op_code op, uint32_t jid, char* path, int parametro);
bool placa_escribir_memoria(uint32_t jid, uint32_t direccion_fisica, uint32_t tamano, void* buffer);
void* placa_leer_memoria(uint32_t jid, uint32_t direccion_fisica, int tamano);

#endif /* JOB_H_ */