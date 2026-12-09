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

void finalizar_cola_bloq(const char* nombre_cola, uint32_t jid){
    pthread_mutex_lock(&mutex_estados);
    t_job* job = buscar_job_por_id(jid); 
    if(job != NULL) {
        cambiar_estado_locked(job, JOB_READY);
        log_info(loggerPLAN, "## (%u) finalizó %s y pasa a READY", jid, nombre_cola);
    } else {
        log_error(loggerPLAN, "No se encontró el Job %u al finalizar la cola %s", jid, nombre_cola);
    }
    pthread_mutex_unlock(&mutex_estados);

    if(job != NULL){
        sem_post(&sem_ready);
    }
}

void colas_bloq_destruir_estatica(t_cola_bloqueante* cola_bloqueante, void (*destructor_elem)(void*)){
    queue_destroy_and_destroy_elements(cola_bloqueante->cola, destructor_elem);
    pthread_mutex_destroy(&(cola_bloqueante->mutex_cola));
    sem_destroy(&(cola_bloqueante->sem_cola));
}