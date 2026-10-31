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

static bool acceso_memoria(uint32_t jid, uint32_t dir, uint32_t tam, void* buf, bool escritura) {
    if (tam == 0 || (uint64_t)dir + tam > tam_memoria) return false;
    t_job* job = buscar_job(jid);
    if (!job) return false;
    uint32_t ini = dir / tam_pagina, fin = (dir + tam - 1) / tam_pagina;

    pthread_mutex_lock(&job->mutex_tabla);
    for (uint32_t m = ini; m <= fin; m++) {
        t_entrada_pagina* e = entrada_por_marco(job, m);
        if (!e) { pthread_mutex_unlock(&job->mutex_tabla); return false; }
        e->uso = true;
        e->ultimo_uso = proximo_acceso();
        if (escritura) e->modificado = true;
    }
    if (escritura) escribir_memoria(buf, dir, tam); else leer_memoria(buf, dir, tam);
    pthread_mutex_unlock(&job->mutex_tabla);

    log_info(loggerPLACA, "## JID: %u - %s - Dir. Física: %u - Tamaño: %u",
             jid, escritura ? "Escritura" : "Lectura", dir, tam);
    return true;
}

bool leer_datos(uint32_t jid, uint32_t dir, uint32_t tam, void* destino){
    return acceso_memoria(jid, dir, tam, destino, false);
}

bool escribir_datos(uint32_t jid, uint32_t dir, uint32_t tam, void* origen){ 
    return acceso_memoria(jid, dir, tam, (void*)origen, true); 
}


bool leer_memoria(void* dst, uint32_t dir, uint32_t tam){
    if ((uint64_t)dir + tam > tam_memoria){
        return false;
    }
    memcpy(dst, (char*)memoria_usuario + dir, tam);
    return true;
}

bool escribir_memoria(void* origen, uint32_t dir, uint32_t tam){
    if ((uint64_t)dir + tam > tam_memoria){
        return false;
    }
    memcpy(origen, (char*)memoria_usuario + dir, tam);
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



