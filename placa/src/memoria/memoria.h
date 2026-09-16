#ifndef MEMORIA_H_
#define MEMORIA_H_

#include <stdbool.h>
#include "jobs/job.h"

static int tam_pagina;


void inicializar_memoria(int tam_memoria, int tam_pagina);
void destruir_memoria(void);

int obtener_marco_libre(void);         
void liberar_marco(int nro_marco);

void leer_memoria(void* destino, int direccion_fisica, int tamanio);
void escribir_memoria(void* origen, int direccion_fisica, int tamanio);

int cantidad_marcos_libres(void);
int cantidad_marcos_totales(void);


int ejecutar_reemplazo(void);
t_entrada_pagina* elegir_victima(t_job* job);

#endif