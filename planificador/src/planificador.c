#include "planificador.h"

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