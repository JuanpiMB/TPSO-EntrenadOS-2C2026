#ifndef SERVICIOS_H
#define SERVICIOS_H

#include <utilsPlanificador/structuresPlanificador.h>
#include <utilsPlanificador/job.h>
#include <planificador.h>
#include <readline/readline.h>
#include <utilsPlanificador/manejoColas.h>


void encolar_servicio(t_cola_servicio* cola_servicio, t_servicio* servicio);
t_servicio* desencolar_servicio(t_cola_servicio* cola_servicio);
char* recibir_input_teclado(int tam_bytes);
void loader(void* archivo, int tamano, int direccion_fisica);
void labeler(int tamano, int direccion_fisica);
void report(int tamano, int direccion_fisica);
void ejecutar_loader(t_servicio* servicio);
void ejecutar_labeler(t_servicio* servicio);
void ejecutar_report(t_servicio* servicio);
void* hilo_labeler(void* arg);
void* hilo_loader(void* arg);
void* hilo_logger(void* arg);

#endif /*SERVICIOS_H*/