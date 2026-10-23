#include "planificador.h"

//t_estados* estados;
t_list* colas[5];
t_list* lista_cores;
pthread_mutex_t mutex_estados = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t mutex_placa = PTHREAD_MUTEX_INITIALIZER;
sem_t sem_planificador_listo, sem_new, sem_ready, sem_cores_libres, sem_multiprogramacion;
int socket_placa, socket_storage;

void iniciar_planificador(void) {
    for(int i = 0; i < 5; i++) colas[i] = list_create();
    /*estados->lista_block = list_create();
    estados->lista_exec = list_create();
    estados->lista_exit = list_create();
    estados->lista_new = list_create();
    estados->lista_ready = list_create();*/
    lista_cores = list_create();
    sem_init(&sem_planificador_listo, 0, 0);
    sem_init(&sem_new, 0, 0);
    sem_init(&sem_ready, 0, 0);
    sem_init(&sem_cores_libres, 0, 0);
    sem_init(&sem_multiprogramacion, 0, configPLAN->grado_multiprogramacion);
    cola_servicios->cola = queue_create();
}