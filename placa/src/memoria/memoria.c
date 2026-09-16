#include "memoria.h"
#include <stdlib.h>
#include <string.h>
#include <pthread.h>



#include "jobs/job.h"
#include "utilsPlaca/configPlaca.h"

static void* memoria_usuario;   
static int tam_memoria;
static int tam_pagina;
static int cant_marcos;
static bool* marcos_ocupados;    

static pthread_mutex_t mutex_marcos = PTHREAD_MUTEX_INITIALIZER;

void inicializar_memoria(int tam_mem, int tam_pag) {
    tam_memoria = tam_mem;
    tam_pagina = tam_pag;
    cant_marcos = tam_memoria / tam_pagina;

    memoria_usuario = malloc(tam_memoria);          // Pide la RAM real
    marcos_ocupados = calloc(cant_marcos, sizeof(bool));

    printf("Memoria iniciada: %d bytes, %d marcos de %d bytes cada uno\n", tam_memoria, cant_marcos, tam_pagina);
}

void destruir_memoria(void) {
    free(memoria_usuario);
    free(marcos_ocupados);
}

int obtener_marco_libre(void) {
    pthread_mutex_lock(&mutex_marcos);
    for (int i = 0; i < cant_marcos; i++) {
        if (!marcos_ocupados[i]) {
            marcos_ocupados[i] = true;
            pthread_mutex_unlock(&mutex_marcos);
            return i;
        }
    }
    pthread_mutex_unlock(&mutex_marcos);
    return -1;   // no hay marcos libres. Hay que reemplazar
}

void liberar_marco(int nro_marco) {
    pthread_mutex_lock(&mutex_marcos);
    marcos_ocupados[nro_marco] = false;
    pthread_mutex_unlock(&mutex_marcos);
}

void leer_memoria(void* destino, int direccion_fisica, int tamanio) {
    memcpy(destino, memoria_usuario + direccion_fisica, tamanio);
}

void escribir_memoria(void* origen, int direccion_fisica, int tamanio) {
    memcpy(memoria_usuario + direccion_fisica, origen, tamanio);
}

int cantidad_marcos_libres(void) {
    int libres = 0;
    for (int i = 0; i < cant_marcos; i++)
        if (!marcos_ocupados[i]) libres++;
    return libres;
}



int ejecutar_reemplazo(void) {
    t_job* job_victima;
    t_entrada_pagina* victima = elegir_victima(&job_victima);  // LRU o Clock-M

    int marco = victima->numero_marco;

    if (victima->modificado) {
        void* contenido = malloc(tam_pagina);
        leer_memoria(contenido, marco * tam_pagina, tam_pagina);
        offload_escribir_pagina(job_victima->jid, victima->numero_pagina, contenido);
        free(contenido);

        log_info(loggerPLACA, "## JID: %d - Bajada al Offload - Página: %d",
                 job_victima->jid, victima->numero_pagina);
    }

    log_info(loggerPLACA, "## Reemplazo - Marco: %d - JID Víctima: %d - Página Víctima: %d",
             marco, job_victima->jid, victima->numero_pagina);

    victima->presente     = false;
    victima->numero_marco = -1;

    return marco;   // se reutiliza directo, sin pasar por el bitmap de marcos
}



t_entrada_pagina* elegir_victima(t_job* job){
    return job-> tabla_paginas;
}