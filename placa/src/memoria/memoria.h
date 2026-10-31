#ifndef MEMORIA_H_
#define MEMORIA_H_

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "jobs/job.h"

typedef struct {
    t_job*   job;
    uint32_t pagina;
} t_duenio_marco;



// Inicialización y limpieza
void inicializar_memoria(uint32_t tam_memoria, uint32_t tam_pagina);
void destruir_memoria(void);

// Gestión de marcos
int obtener_marco_libre(void);         
void liberar_marco(uint32_t nro_marco);

// Lectura y escritura en memoria física
static bool acceso_memoria(uint32_t jid, uint32_t dir, uint32_t tam, void* buf, bool escritura);
bool leer_datos(uint32_t jid, uint32_t dir, uint32_t tam, void* destino);
bool escribir_datos(uint32_t jid, uint32_t dir, uint32_t tam, void* origen);
bool leer_memoria(void* dst, uint32_t dir, uint32_t tam);
bool escribir_memoria(void* origen, uint32_t dir, uint32_t tam);


uint32_t cantidad_marcos_libres(void);
uint32_t cantidad_marcos_totales(void);

// Reemplazo de páginas

#endif /* MEMORIA_H_ */