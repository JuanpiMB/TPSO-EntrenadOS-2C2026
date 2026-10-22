#include "job.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <pthread.h>

#include "memoria/memoria.h"
#include "ofload/ofload.h"
#include "utilsPlaca/configPlaca.h"

static t_list* jobs = NULL;
static pthread_mutex_t mutex_jobs = PTHREAD_MUTEX_INITIALIZER;

void inicializar_jobs(void) {
    pthread_mutex_lock(&mutex_jobs);
    if (jobs == NULL) {
        jobs = list_create();
    }
    pthread_mutex_unlock(&mutex_jobs);
}

uint32_t crear_job(uint32_t jid, const char* path_pseudocodigo) {
    
    if (jid == NULL || buscar_job_sin_lock(jid) != NULL) {
        pthread_mutex_unlock(&mutex_jobs);
        return -1;                       // JID repetido
    }

    pthread_mutex_lock(&mutex_jobs);
    t_job* job = malloc(sizeof(t_job));

    job->jid = jid;
    job->path_pseudocodigo = path_pseudocodigo;
    job->cantidad_paginas = 0;
    job->tabla_paginas = NULL;
    pthread_mutex_init(&job->mutex_tabla, NULL);
    list_add(jobs, job);
    pthread_mutex_unlock(&mutex_jobs);
    return jid;
}

t_job* buscar_job(uint32_t jid) {
    pthread_mutex_lock(&mutex_jobs);
    t_job* encontrado = buscar_job_sin_lock(jid);
    pthread_mutex_unlock(&mutex_jobs);
    return encontrado;
}

t_job* buscar_job_sin_lock(uint32_t jid) {
    for (int i = 0; i < list_size(jobs); i++) {
        t_job* job = list_get(jobs, i);
        if (job->jid == jid) return job;
    }
    return NULL;
}

void finalizar_job(uint32_t jid) {
    pthread_mutex_lock(&mutex_jobs);
    
    t_job* job = NULL;
    int index_a_eliminar = -1;

    for (int i = 0; i < list_size(jobs); i++) {
        t_job* actual = list_get(jobs, i);
        if (actual->jid == jid) {
            job = actual;
            index_a_eliminar = i;
            break;
        }
    }

    if (job == NULL) {
        pthread_mutex_unlock(&mutex_jobs);
        return;
    }

    // Removerlo de la lista antes de liberar su memoria
    list_remove(jobs, index_a_eliminar);
    pthread_mutex_unlock(&mutex_jobs);

    pthread_mutex_lock(&job->mutex_tabla);

    // Liberar marcos asignados y estructura en offload
    for (uint32_t i = 0; i < job->cantidad_paginas; i++) {
        t_entrada_pagina* entrada = &job->tabla_paginas[i];
        if (entrada->presente && entrada->numero_marco >= 0) {
            liberar_marco((uint32_t)entrada->numero_marco);
        }
        offload_liberar_pagina(jid, i);
    }

    pthread_mutex_unlock(&job->mutex_tabla);
    pthread_mutex_destroy(&job->mutex_tabla);

    free(job->tabla_paginas);
    free(job->path_pseudocodigo);
    free(job);
}

int32_t asignar_espacio(uint32_t jid, uint32_t tamanio) {
    
    t_job* job = buscar_job(jid);
    if (job == NULL) return -1;

    uint32_t cant_paginas_nuevas = (tamanio + configPLACA->tam_pagina - 1) / configPLACA->tam_pagina;

    pthread_mutex_lock(&job->mutex_tabla);

    uint32_t pagina_inicio = job->cantidad_paginas;
    uint32_t total_paginas = pagina_inicio + cant_paginas_nuevas;

    if (!(offload_reservar_paginas(jid, pagina_inicio, cant_paginas_nuevas))) {
        pthread_mutex_unlock(&job->mutex_tabla);
        return -1;
    }
    
    t_entrada_pagina* nueva_tabla = realloc(job->tabla_paginas, sizeof(t_entrada_pagina) * total_paginas);
    if (nueva_tabla == NULL) {
        pthread_mutex_unlock(&job->mutex_tabla);
        return -1;
    }
    job->tabla_paginas = nueva_tabla;

    for (uint32_t i = 0; i < cant_paginas_nuevas; i++) {
        uint32_t idx = pagina_inicio + i;
        job->tabla_paginas[idx].numero_pagina = idx;
        job->tabla_paginas[idx].numero_marco  = -1;
        job->tabla_paginas[idx].presente      = false;
        job->tabla_paginas[idx].uso           = false;
        job->tabla_paginas[idx].modificado    = false;
        job->tabla_paginas[idx].lockeada      = false;
        job->tabla_paginas[idx].ultimo_uso    = 0;
    }

    job->cantidad_paginas = total_paginas;

    pthread_mutex_unlock(&job->mutex_tabla);

    return (int32_t)(pagina_inicio * configPLACA->tam_pagina);
}

bool liberar_espacio(uint32_t jid, uint32_t direccion_logica) {
    t_job* job = buscar_job(jid);
    if (job == NULL) return false;

    pthread_mutex_lock(&job->mutex_tabla);

    // Si el protocolo pide liberar todas las páginas del job:
    for (uint32_t i = 0; i < job->cantidad_paginas; i++) {
        t_entrada_pagina* entrada = &job->tabla_paginas[i];
        if (entrada->presente && entrada->numero_marco >= 0) {
            liberar_marco((uint32_t)entrada->numero_marco);
            entrada->presente = false;
            entrada->numero_marco = -1;
        }
        offload_liberar_pagina(jid, i);
    }

    pthread_mutex_unlock(&job->mutex_tabla);
    return true;
}

int32_t obtener_marco(uint32_t jid, uint32_t numero_pagina) {
    t_job* job = buscar_job(jid);
    if (job == NULL) return -1;

    pthread_mutex_lock(&job->mutex_tabla);

    if (numero_pagina >= job->cantidad_paginas) {
        pthread_mutex_unlock(&job->mutex_tabla);
        return -1;
    }

    t_entrada_pagina* pagina = &job->tabla_paginas[numero_pagina];
    int32_t marco = -1;

    if (pagina->presente && pagina->numero_marco >= 0) {
        marco = pagina->numero_marco;
        pagina->lockeada  = true;               
        pagina->uso       = true;               
        pagina->ultimo_uso = proximo_acceso();  
    }

    pthread_mutex_unlock(&job->mutex_tabla);
    return marco;  // -1 Page Fault
}

uint32_t cargar_pagina(uint32_t jid, uint32_t nro_pagina) {
    t_job* job = buscar_job(jid);
    if (job == NULL) return -1;

    // 1. Conseguir marco o reemplazar
    u_int32_t marco = obtener_marco_libre();
    if (marco == -1) {
        marco = ejecutar_reemplazo();
        if (marco == -1) return -1;
    }

    // 2. Traer contenido desde Offload
    void* contenido = malloc(configPLACA->tam_pagina);
    offload_leer_pagina(jid, nro_pagina, contenido);

    // 3. Copiar a memoria física
    escribir_memoria(contenido, (uint32_t)marco * configPLACA->tam_pagina, configPLACA->tam_pagina);
    free(contenido);

    // 4. Actualizar la tabla de páginas del Job
    pthread_mutex_lock(&job->mutex_tabla);
    if (nro_pagina < job->cantidad_paginas) {
        t_entrada_pagina* entrada = &job->tabla_paginas[nro_pagina];
        entrada->numero_marco = marco;
        entrada->presente     = true;
        entrada->uso          = true;
        entrada->modificado   = false;
        entrada->ultimo_uso   = proximo_acceso();
    }
    pthread_mutex_unlock(&job->mutex_tabla);
    
    return marco;
}

uint64_t proximo_acceso() {
    return 0;
}

void deslockear_paginas(uint32_t jid) {
    t_job* job = buscar_job(jid);
    if (job == NULL) return;

    pthread_mutex_lock(&job->mutex_tabla);
    for (uint32_t i = 0; i < job->cantidad_paginas; i++) {
        job->tabla_paginas[i].lockeada = false;
    }
    pthread_mutex_unlock(&job->mutex_tabla);

    log_info(loggerPLACA, "## (%u) - Deslockeo de páginas", jid);
}