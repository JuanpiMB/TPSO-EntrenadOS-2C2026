#include "planificador.h"
#include "servicios.h"
#include "peticionesStorage.h"

//t_estados* estados;
t_list* colas[5];
t_list* lista_cores;
pthread_mutex_t mutex_estados = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_placa = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_storage = PTHREAD_MUTEX_INITIALIZER;
sem_t sem_planificador_listo, sem_new, sem_ready, sem_cores_libres, sem_multiprogramacion;
t_cola_bloqueante cola_loader, cola_labeler, cola_logger, cola_storage;
t_placa* placa;
t_storage* storage;
t_dictionary* diccionario_job;

static void destruir_job_plan(void* elem) {
    t_job* job = (t_job*) elem;
    if (job == NULL) return;
    if (job->asignaciones_memoria != NULL) {
        list_destroy_and_destroy_elements(job->asignaciones_memoria, free);
    }
    free(job->path);
    free(job);
}

static void destruir_core_plan(void* elem) {
    t_core* core = (t_core*) elem;
    if (core == NULL) return;
    if (core->socket != -1) close(core->socket);
    if (core->socket_interrupt != -1) close(core->socket_interrupt);
    if (core->peticion_pendiente != NULL && core->destructor_pendiente != NULL) {
        core->destructor_pendiente(core->peticion_pendiente);
    }
    free(core);
}

void destruir_planificador(void) {
    pthread_mutex_lock(&mutex_estados);
    if (diccionario_job != NULL) {
        dictionary_destroy_and_destroy_elements(diccionario_job, destruir_job_plan);
        diccionario_job = NULL;
    }
    // Las listas colas[0..4] apuntaban a los mismos t_job* ya liberados arriba
    for (int i = 0; i < 5; i++) {
        if (colas[i] != NULL) {
            list_destroy(colas[i]);
            colas[i] = NULL;
        }
    }
    if (lista_cores != NULL) {
        list_destroy_and_destroy_elements(lista_cores, destruir_core_plan);
        lista_cores = NULL;
    }
    pthread_mutex_unlock(&mutex_estados);

    colas_bloq_destruir_estatica(&cola_labeler, destruir_servicio);
    colas_bloq_destruir_estatica(&cola_loader, destruir_servicio);
    colas_bloq_destruir_estatica(&cola_logger, destruir_servicio);
    colas_bloq_destruir_estatica(&cola_storage, destruir_peticion);

    if (placa != NULL) {
        if (placa->socket != -1) close(placa->socket);
        free(placa);
        placa = NULL;
    }
    if (storage != NULL) {
        if (storage->socket != -1) close(storage->socket);
        free(storage);
        storage = NULL;
    }

    sem_destroy(&sem_planificador_listo);
    sem_destroy(&sem_new);
    sem_destroy(&sem_ready);
    sem_destroy(&sem_cores_libres);
    sem_destroy(&sem_multiprogramacion);

    pthread_mutex_destroy(&mutex_estados);
    pthread_mutex_destroy(&mutex_placa);
    pthread_mutex_destroy(&mutex_storage);
}

void iniciar_planificador(void) {
    for(int i = 0; i < 5; i++) colas[i] = list_create();
    lista_cores = list_create();
    sem_init(&sem_planificador_listo, 0, 0);
    sem_init(&sem_new, 0, 0);
    sem_init(&sem_ready, 0, 0);
    sem_init(&sem_cores_libres, 0, 0);
    sem_init(&sem_multiprogramacion, 0, configPLAN->grado_multiprogramacion);
    //inicializacion de modulos
    placa = malloc(sizeof(t_placa));
    storage = malloc(sizeof(t_storage));
    //inicializacion de colas de servicios
    cola_bloq_inicializar(&cola_labeler);
    cola_bloq_inicializar(&cola_loader);
    cola_bloq_inicializar(&cola_logger);
    cola_bloq_inicializar(&cola_storage);
    diccionario_job = dictionary_create();
}