#include "job.h"
#include <stdlib.h>
#include <pthread.h>

static t_list* jobs;                    // lista de t_job*, PRIVADA a este .c
static pthread_mutex_t mutex_jobs = PTHREAD_MUTEX_INITIALIZER;


t_entrada_pagina* crear_tabla_paginas(int cantidad_paginas) {
    t_entrada_pagina* tabla = malloc(sizeof(t_entrada_pagina) * cantidad_paginas);
    for (int i = 0; i < cantidad_paginas; i++) {
        tabla[i].numero_pagina = i;
        tabla[i].numero_marco  = -1;      // sin marco asignado todavía
        tabla[i].presente      = false;
        tabla[i].uso           = false;
        tabla[i].modificado    = false;
        tabla[i].lockeada      = false;
        tabla[i].ultimo_uso      = 0;
    }
    return tabla;
}


void inicializar_jobs(void) {
    jobs = list_create();
}

void crear_job(int jid, char* path_pseudocodigo) {
    t_job* job = malloc(sizeof(t_job));
    job->jid = jid;
    job->path_pseudocodigo = strdup(path_pseudocodigo);
    job->cantidad_paginas = 0;
    job->tabla_paginas = NULL;   // se crea recién en la Asignación de espacio

    pthread_mutex_lock(&mutex_jobs);
    list_add(jobs, job);
    pthread_mutex_unlock(&mutex_jobs);
}

t_job* buscar_job(int jid) {
    pthread_mutex_lock(&mutex_jobs);
    t_job* encontrado = NULL;
    for (int i = 0; i < list_size(jobs); i++) {
        t_job* job = list_get(jobs, i);
        if (job->jid == jid) {
            encontrado = job;
            break;
        }
    }
    pthread_mutex_unlock(&mutex_jobs);
    return encontrado;
}

void eliminar_job(t_job* job) {
    pthread_mutex_destroy(&job->mutex_tabla);
    free(job->tabla_paginas);
    free(job->path_pseudocodigo);
    free(job);
}