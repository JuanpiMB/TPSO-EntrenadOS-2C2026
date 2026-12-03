#include "manejoColas.h"

void cola_bloq_inicializar(t_cola_bloqueante* cola_bloqueante){
    cola_bloqueante->cola = queue_create();
    pthread_mutex_init(&(cola_bloqueante->mutex_cola), NULL);
    sem_init(&(cola_bloqueante->sem_cola), 0, 0);
}

void cola_bloq_encolar(t_cola_bloqueante* cola_bloqueante, void* elem){
    pthread_mutex_lock(&(cola_bloqueante->mutex_cola));
    queue_push(cola_bloqueante->cola, elem);
    pthread_mutex_unlock(&(cola_bloqueante->mutex_cola));
    sem_post(&(cola_bloqueante->sem_cola));
}

void* cola_bloq_desencolar(t_cola_bloqueante* cola_bloqueante){
    sem_wait(&(cola_bloqueante->sem_cola));
    pthread_mutex_lock(&(cola_bloqueante->mutex_cola));
    void* elemento_retorno = queue_pop(cola_bloqueante->cola);
    pthread_mutex_unlock(&(cola_bloqueante->mutex_cola));
    return elemento_retorno;
}

void cola_bloq_destruir(t_cola_bloqueante* cola_bloqueante){
    queue_destroy_and_destroy_elements(cola_bloqueante->cola, free);
    pthread_mutex_destroy(&(cola_bloqueante->mutex_cola));
    sem_destroy(&(cola_bloqueante->sem_cola));
    free(cola_bloqueante);
}

void destructor_cola(void* elem){
    if (elem != NULL){
        t_servicio* servicio = (t_servicio*) elem;
        free(servicio->nombre_archivo);
        if (servicio->tramos != NULL){
            list_destroy_and_destroy_elements(servicio->tramos, free);
        }
        free(servicio);
    }
}