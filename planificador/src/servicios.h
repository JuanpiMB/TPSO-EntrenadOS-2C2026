#ifndef SERVICIOS_H
#define SERVICIOS_H

#include <utils/utils.h>
#include <utilsPlanificador/structuresPlanificador.h>
#include <utilsPlanificador/job.h>
#include <planificador.h>
#include <readline/readline.h>


void encolar_servicio(t_cola_servicio* cola_servicio, t_servicio* servicio);
t_servicio* desencolar_servicio(t_cola_servicio* cola_servicio);
char* recibir_input_teclado(int tam_bytes);
void loader(void* archivo, int tamano, int direccion_fisica);
void labeler(int tamano, int direccion_fisica);
void report(int tamano, int direccion_fisica);

#endif /*SERVICIOS_H*/