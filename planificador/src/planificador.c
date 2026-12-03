#include "planificador.h"

//t_estados* estados;
t_list* colas[5];
t_list* lista_cores;
pthread_mutex_t mutex_estados = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_placa = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_storage = PTHREAD_MUTEX_INITIALIZER;
sem_t sem_planificador_listo, sem_new, sem_ready, sem_cores_libres, sem_multiprogramacion;
t_cola_servicio cola_loader, cola_labeler, cola_logger;
t_cola_peticion_storage cola_storage;
t_placa* placa;
t_storage* storage;
t_dictionary* diccionario_job;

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
    cola_labeler.cola = queue_create();
    pthread_mutex_init(&(cola_labeler.mutex_servicio), NULL);
    sem_init(&(cola_labeler.sem_servicio), 0, 0);
    cola_loader.cola = queue_create();
    pthread_mutex_init(&(cola_loader.mutex_servicio), NULL);
    sem_init(&(cola_loader.sem_servicio), 0, 0);
    cola_logger.cola = queue_create();
    pthread_mutex_init(&(cola_logger.mutex_servicio), NULL);
    sem_init(&(cola_logger.sem_servicio), 0, 0);
    cola_storage.cola = queue_create();
    pthread_mutex_init(&(cola_storage.mutex_servicio), NULL);
    sem_init(&(cola_storage.sem_servicio), 0, 0);
    diccionario_job = dictionary_create();
}