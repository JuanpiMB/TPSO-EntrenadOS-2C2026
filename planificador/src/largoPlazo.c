#include "largoPlazo.h"
#include "planificador.h"
#include "utilsPlanificador/job.h"

void* hilo_largo_plazo(void* arg){
    while(1){
        sem_wait(&sem_new);
        sem_wait(&sem_multiprogramacion);

        pthread_mutex_lock(&mutex_estados);
        t_job* job = lista_get(colas[NEW], 0);
        cambiar_estado_lock(job, READY);
        pthread_mutex_unlock(&mutex_estados);

        sem_post(&sem_ready);
    }
    return NULL;
}
