#include "cortoPlazo.h"

// Ejecuta cuando el quantum expira
static void quantum_expirado(t_core* core);


// Hilo del temporizador: duerme el quantum y luego ejecuta la expiración si sigue activo - desaloja de cpu
static void* timer_quantum_thread(void* arg) ;

//se llama al enviar un proceso a esa CPU
static void iniciar_timer_quantum(t_core* core, int quantum_ms);

//cuando el proceso termina antes del quantum - no se elimina el quantum sino que desactiva la alert al cumplirse el quantum
void cancelar_timer_quantum(t_core* core);

void* hilo_planificador_corto_plazo(void* args);

int identificar_algoritmo_planificacion(char* algoritmo_planificacion){
    if (strcmp(algoritmo_planificacion, "FIFO") == 0) return ALG_FIFO;
    else if (strcmp(algoritmo_planificacion, "RR") == 0) return ALG_ROUND_ROBIN;
    else if (strcmp(algoritmo_planificacion, "HRRN") == 0) return ALG_HRRN;
    else return -1;
}

pthread_t iniciar_hilo_planificador_corto_plazo();

t_core* obtener_core_por_id(int id);

bool enviar_interrupcion(int identificador_cpu, int motivo);

t_core* obtener_core_libre();

int cantidad_colas (t_list* algoritmos_colas);

void encolar_en_ready(t_job* job){
    pthread_mutex_lock(&mutex_estados);
    list_add(colas[JOB_READY], job);
    pthread_mutex_unlock(&mutex_estados);
    log_info(loggerPLAN, "## %d - Pasa a READY", job->jid);
    sem_post(&sem_ready);
}

void encolar_en_ready_al_principio(t_job* job){
    pthread_mutex_lock(&mutex_estados);
    list_add_in_index(colas[JOB_READY], 0, job);
    pthread_mutex_unlock(&mutex_estados);
    log_info(loggerPLAN, "## %d - Pasa a READY", job->jid);
    sem_post(&sem_ready);
}

// Busca (sin remover) un pcb por pid en EXEC o en la(s) cola(s) de Ready.
// Devuelve NULL si no está en ninguna (ej: bloqueado esperando otro mutex, en SLEEP, en NEW, o ya no existe)
t_job* buscar_job_activo(int jid){
    pthread_mutex_lock(&mutex_estados);
    for (int j = 1; j < 3; j++){ //EXEC es la cola de indice 1, y READY es la cola de indice 2
        for (int i = 0; i < list_size(colas[j]); i++){
            t_job* candidato = list_get(colas[j], i);
            if ((candidato->jid) == jid){
                pthread_mutex_unlock(&mutex_estados);
                return candidato;
            }
        }        
    }
    pthread_mutex_unlock(&mutex_estados);
    return NULL;
}

static double prioridad_hrrn(t_job* job) {
    double espera = (double)(ahora_ms() - job->arribo);   // arribo = última entrada a READY
    return (espera + job->estimacion_prox_rafaga) / job->estimacion_prox_rafaga;
}

void actualizar_estimacion(t_job* job){
    double alfa = configPLAN->hrrn_alfa;
    job->ultima_rafaga = (double)(ahora_ms() - job->ultimo_cambio_estado);
    job->estimacion_prox_rafaga = alfa * job->ultima_rafaga
                                + (1 - alfa) * job->estimacion_prox_rafaga;
}

static void* mayor_ratio(void* a, void* b) {
    t_job* ja = a;
    t_job* jb = b;
    // >= para que ante empate gane el primero de la lista (orden FIFO)
    if (estimacion(ja) >= estimacion(jb)) return ja;
    return jb;
}

//ASUME MUTEX TOMADO
t_job* elegir_proximo_hrrn(void){
    for (int i = 0; i < list_size(colas[JOB_READY]); i++) {
        t_job* j = list_get(colas[JOB_READY], i);
        log_info(loggerPLAN, "## (%d) - Prioridad HRRN calculada: %.2f - Estimación próxima ráfaga: %.2f",
                 j->jid, prioridad_hrrn(j), j->estimacion_prox_rafaga);
    }

    t_job* elegido = list_get_maximum(colas[JOB_READY], mayor_ratio);
    list_remove_element(colas[JOB_READY], elegido);
    return elegido;
}

t_core* buscar_core_menor_prioridad();