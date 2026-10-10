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

void leer_memoria(void* destino, uint32_t direccion_fisica, uint32_t tamanio) {
    uint8_t* base = (uint8_t*)memoria_usuario;
    memcpy(destino, base + direccion_fisica, tamanio);
}

void escribir_memoria(void* origen, uint32_t direccion_fisica, uint32_t tamanio) {
    uint8_t* base = (uint8_t*)memoria_usuario;
    memcpy(base + direccion_fisica, origen, tamanio);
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

int ejecutar_reemplazo(void) {
    t_job* job_victima = NULL;
    t_entrada_pagina* victima = elegir_victima(&job_victima);

    if (victima == NULL || job_victima == NULL) {
        return -1;
    }

    int marco = victima->numero_marco;

    if (victima->modificado) {
        void* contenido = malloc(tam_pagina);
        leer_memoria(contenido, (uint32_t)marco * tam_pagina, tam_pagina);
        offload_escribir_pagina(job_victima->jid, victima->numero_pagina, contenido);
        free(contenido);

        log_info(loggerPLACA, "## JID: %d - Bajada al Offload - Página: %d",
                 job_victima->jid, victima->numero_pagina);
    }

    log_info(loggerPLACA, "## Reemplazo - Marco: %d - JID Víctima: %d - Página Víctima: %d",
             marco, job_victima->jid, victima->numero_pagina);

    victima->presente     = false;
    victima->numero_marco = -1;

    return marco;
}

t_entrada_pagina* elegir_victima(t_job** out_job) {
    // TODO: Implementar algoritmo de reemplazo (LRU / Clock-M)
    // Asignar a *out_job el puntero al job dueño de la página seleccionada
    return NULL;
}