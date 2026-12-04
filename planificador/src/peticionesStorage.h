#ifndef PETICIONESSTORAGE_H
#define PETICIONESSTORAGE_H

#include <utilsPlanificador/structuresPlanificador.h>
#include <utilsPlanificador/job.h>
#include <planificador.h>
#include <readline/readline.h>
#include <utilsPlanificador/manejoColas.h>

bool enviar_eliminar_checkpoint_storage(char* nombre_checkpoint);
bool enviar_guardar_checkpoint_storage(char* nombre_checkpoint, uint32_t tamano, void* buffer);
void* enviar_cargar_checkpoint_storage(char* nombre_checkpoint, uint32_t* tamano_checkpoint);
void ejecutar_report(t_servicio* servicio);
void destruir_peticion(void* elem);
bool ejecutar_peticion_storage(t_peticion_storage* peticion);
void* hilo_storage(void* arg);

#endif /*PETICIONESSTORAGE_H*/