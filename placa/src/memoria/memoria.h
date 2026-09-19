#ifndef MEMORIA_H_
#define MEMORIA_H_

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "jobs/job.h"

// Inicialización y limpieza
void inicializar_memoria(uint32_t tam_memoria, uint32_t tam_pagina);
void destruir_memoria(void);

// Gestión de marcos
int obtener_marco_libre(void);         
void liberar_marco(uint32_t nro_marco);

// Lectura y escritura en memoria física
void leer_memoria(void* destino, uint32_t direccion_fisica, uint32_t tamanio);
void escribir_memoria(void* origen, uint32_t direccion_fisica, uint32_t tamanio);


uint32_t cantidad_marcos_libres(void);
uint32_t cantidad_marcos_totales(void);

// Reemplazo de páginas
int ejecutar_reemplazo(void);
t_entrada_pagina* elegir_victima(t_job** job);

#endif /* MEMORIA_H_ */