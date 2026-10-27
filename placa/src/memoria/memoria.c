#include "memoria.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <pthread.h>

#include "jobs/job.h"
#include "utilsPlaca/configPlaca.h"

static void* memoria_usuario = NULL;   
static uint32_t tam_memoria = 0;
static uint32_t tam_pagina = 0;
static uint32_t cant_marcos = 0;
static bool* marcos_ocupados = NULL;    

static pthread_mutex_t mutex_marcos = PTHREAD_MUTEX_INITIALIZER;

void inicializar_memoria(uint32_t tam_mem, uint32_t tam_pag) {
    tam_memoria = tam_mem;
    tam_pagina = tam_pag;
    cant_marcos = tam_memoria / tam_pagina;

    memoria_usuario = malloc(tam_memoria);
    marcos_ocupados = calloc(cant_marcos, sizeof(bool));

    printf("Memoria iniciada: %u bytes, %u marcos de %u bytes cada uno\n", 
           tam_memoria, cant_marcos, tam_pagina);
}

void destruir_memoria(void) {
    pthread_mutex_destroy(&mutex_marcos);
    free(memoria_usuario);
    free(marcos_ocupados);
    memoria_usuario = NULL;
    marcos_ocupados = NULL;
}

int obtener_marco_libre(void) {
    pthread_mutex_lock(&mutex_marcos);
    for (uint32_t i = 0; i < cant_marcos; i++) {
        if (!marcos_ocupados[i]) {
            marcos_ocupados[i] = true;
            pthread_mutex_unlock(&mutex_marcos);
            return (int)i;
        }
    }
    pthread_mutex_unlock(&mutex_marcos);
    return -1;   // No hay marcos libres, requiere reemplazo
}

void liberar_marco(uint32_t nro_marco) {
    pthread_mutex_lock(&mutex_marcos);
    if (nro_marco < cant_marcos) {
        marcos_ocupados[nro_marco] = false;
    }
    pthread_mutex_unlock(&mutex_marcos);
}

// Busca la entrada del Job que está residente en ese marco.
// Llamar con job->mutex_tabla tomado.
static t_entrada_pagina* entrada_por_marco(t_job* job, uint32_t marco) {
    for (uint32_t i = 0; i < job->cantidad_paginas; i++) {
        t_entrada_pagina* e = &job->tabla_paginas[i];
        if (e->presente && e->numero_marco == (int32_t) marco) return e;
    }
    return NULL;
}

static bool validar_espacio(uint32_t jid, uint32_t dir_fisica, uint32_t tamanio, void* buffer, bool escritura) {
    if (tamanio == 0) return false;

    t_job* job = buscar_job(jid);
    if (job == NULL) return false;

    uint32_t tp = configPLACA->tam_pagina;
    uint32_t marco_ini = dir_fisica / tp;
    uint32_t marco_fin = (dir_fisica + tamanio - 1) / tp;

    pthread_mutex_lock(&job->mutex_tabla);

    // 1. Todo el rango tiene que caer en páginas residentes de ESTE Job
    for (uint32_t marco = marco_ini; marco <= marco_fin; marco++) {
        if (entrada_por_marco(job, marco) == NULL) {
            pthread_mutex_unlock(&job->mutex_tabla);
            return false;
        }
    }

    // 2. Actualizar bits y acceder a memoria
    for (uint32_t marco = marco_ini; marco <= marco_fin; marco++) {
        t_entrada_pagina* e = entrada_por_marco(job, marco);
        e->uso = true;
        e->ultimo_uso = proximo_acceso();
        if (escritura) e->modificado = true;
    }

    if (escritura){
        escribir_memoria(buffer, dir_fisica, tamanio);
    }
    
    else{
        leer_memoria(buffer, dir_fisica, tamanio);
    }   

    pthread_mutex_unlock(&job->mutex_tabla);

    usleep(configPLACA->retardo_memoria * 1000);   // fuera del mutex

    log_info(loggerPLACA, "## JID: %u - %s - Dir. Física: %u - Tamaño: %u",
             jid, escritura ? "Escritura" : "Lectura", dir_fisica, tamanio);
    return true;
}

bool leer_datos(uint32_t jid, uint32_t dir_fisica, uint32_t tamanio, void* destino) {
    if (!(validar_espacio(jid, dir_fisica, tamanio, destino, false))){
        return false;
    }
    if (!(leer_memoria(destino, dir_fisica, tamanio))){
        return false;
    }
    log_info(loggerPLACA, "## JID: %u - %s - Dir. Física: %u - Tamaño: %u",
             jid, "Lectura", dir_fisica, tamanio);
    return true;

}

bool escribir_datos(uint32_t jid, uint32_t dir_fisica, uint32_t tamanio, void* origen) {
    if (!(validar_espacio(jid, dir_fisica, tamanio, origen, false))){
        return false;
    }
    if (!(escribir_memoria(origen, dir_fisica, tamanio))){
        return false;
    }
    log_info(loggerPLACA, "## JID: %u - %s - Dir. Física: %u - Tamaño: %u",
             jid, "Escritura", dir_fisica, tamanio);
    return true;
}

bool leer_memoria(void* destino, uint32_t direccion_fisica, uint32_t tamanio){
    return true;
}
bool escribir_memoria(void* origen, uint32_t direccion_fisica, uint32_t tamanio){
    return true;
}


uint32_t cantidad_marcos_libres(void) {
    uint32_t libres = 0;
    pthread_mutex_lock(&mutex_marcos);
    for (uint32_t i = 0; i < cant_marcos; i++) {
        if (!marcos_ocupados[i]) {
            libres++;
        }
    }
    pthread_mutex_unlock(&mutex_marcos);
    return libres;
}

uint32_t cantidad_marcos_totales(void) {
    return cant_marcos;
}


