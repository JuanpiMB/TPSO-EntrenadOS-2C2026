#include "cortoPlazo.h"

// Ejecuta cuando el quantum expira
static void quantum_expirado(t_core* core){
    log_info(loggerPLAN, "HACER");

}

// Hilo del temporizador: duerme el quantum y luego ejecuta la expiración si sigue activo - desaloja de cpu
static void* timer_quantum_thread(void* arg){
    t_quantum* q = arg; // es como si fuese un void* pero para pthreads
    int ms = configPLAN->rr_quantum;

    struct timespec ts = {
        .tv_sec = ms/1000,
        .tv_nsec = (ms%1000) * 1000000L
    };

    nanosleep(&ts, NULL);
    pthread_mutex_lock(&mutex_estados);
    t_job* job = buscar_job_por_id(q->jid);
    if(job != NULL && job->estado == JOB_EXEC && job->nro_despacho == q->despacho){
        enviar_interrupcion(q->core->socket_interrupt, q->jid, PLAN_CORE_INTERRUPCION);
    }
    pthread_mutex_unlock(&mutex_estados);
    free(q);
    return NULL;
}

//se llama al enviar un proceso a esa CPU
static void iniciar_timer_quantum(t_core* core, int quantum_ms){
    log_info(loggerPLAN, "HACER");

}

//cuando el proceso termina antes del quantum - no se elimina el quantum sino que desactiva la alert al cumplirse el quantum
void cancelar_timer_quantum(t_core* core){
    log_info(loggerPLAN, "HACER");

}

int identificar_algoritmo_planificacion(char* algoritmo_planificacion){
    if (strcmp(algoritmo_planificacion, "FIFO") == 0) return ALG_FIFO;
    else if (strcmp(algoritmo_planificacion, "RR") == 0) return ALG_ROUND_ROBIN;
    else if (strcmp(algoritmo_planificacion, "HRRN") == 0) return ALG_HRRN;
    else return -1;
}

void enviar_interrupcion(int socket_cpu, int jid, int motivo){
    t_paquete* paquete = crear_paquete(motivo);
    agregar_a_paquete(paquete, &jid, sizeof(uint32_t));
    enviar_paquete(paquete, socket_cpu);
    eliminar_paquete(paquete);
}

// ANTES DE ESTA FUNCION HAY QUE TOMAR SI O SI EL MUTEX DE ESTADO
static t_core* obtener_core_libre(){
    for(int i = 0; i < list_size(lista_cores); i++){
        t_core* c = list_get(lista_cores, i);
        if(c->ocupado == false) return c;
    }
    return NULL;
}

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

// Busca (sin remover) un job por jid en EXEC o en la(s) cola(s) de Ready.
// Devuelve NULL si no está en ninguna (ej: bloqueado esperando otro mutex, o ya no existe)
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
    if (prioridad_hrrn(ja) >= prioridad_hrrn(jb)) return ja;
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

void* hilo_planificador_corto_plazo(void* args){
    int algoritmo = identificar_algoritmo_planificacion(configPLAN->algoritmo_planificacion);

    while(1){
        sem_wait(&sem_ready);
        sem_wait(&sem_cores_libres);

        pthread_mutex_lock(&mutex_estados);
        t_core* core = obtener_core_libre();
        if(core == NULL){
            pthread_mutex_unlock(&mutex_estados);
            sem_post(&sem_ready); // se desconecto el core justo, asi q devolvemos el job que ibamos a usar
            continue;
        }

        t_job* job;
        if (algoritmo == ALG_HRRN) 
            job = elegir_proximo_hrrn(); // esto para HRRN
        else 
            job = list_get(colas[JOB_READY], 0);  // esto saca en orden fifo (sirve obviamente para FIFO, y tambien para RR)

        core->ocupado = true;
        core->job_actual = job;
        cambiar_estado_locked(job, JOB_EXEC);

        // me guardo los datos de ese job que entro a ejecutar para mandarlo a core
        uint32_t jid = job->jid;
        uint32_t despacho = job->nro_despacho;
        t_registros registros = job->registros;
        int socket = core->socket;
        pthread_mutex_unlock(&mutex_estados);

        t_paquete* p = crear_paquete(PLAN_CORE_ENVIAR_JOB);
        agregar_a_paquete(p, &jid, sizeof(jid));
        //agregar_a_paquete(p, &registros, sizeof(registros));
        agregar_a_paquete(p, &registros.PC, sizeof(uint32_t));
        agregar_a_paquete(p, &registros.P0, sizeof(uint32_t));
        agregar_a_paquete(p, &registros.P1, sizeof(uint32_t));
        agregar_a_paquete(p, &registros.P2, sizeof(uint32_t));
        agregar_a_paquete(p, &registros.P3, sizeof(uint32_t));
        agregar_a_paquete(p, &registros.P4, sizeof(uint32_t));
        agregar_a_paquete(p, &registros.P5, sizeof(uint32_t));
        agregar_a_paquete(p, &registros.AX, sizeof(uint32_t));
        agregar_a_paquete(p, &registros.BX, sizeof(uint32_t));
        agregar_a_paquete(p, &registros.CX, sizeof(uint32_t));
        agregar_a_paquete(p, &registros.DX, sizeof(uint32_t));
        agregar_a_paquete(p, &registros.E1, sizeof(uint32_t));
        agregar_a_paquete(p, &registros.E2, sizeof(uint32_t));
        agregar_a_paquete(p, &registros.E3, sizeof(uint32_t)); // NAHUEL: LO PONGO ASI PARA QUE DESEMPAQUETE IGUAL QUE COMO EMPEQUETA CORE
        agregar_a_paquete(p, &despacho, sizeof(despacho));

        enviar_paquete(p, socket);
        eliminar_paquete(p);

        log_info(loggerPLAN, "%s: Enviando job JID %d a Core ID %d", configPLAN->algoritmo_planificacion, job->jid, core->identificador);

        if(algoritmo == ALG_ROUND_ROBIN){
            t_quantum* q = malloc(sizeof(t_quantum));
            q->core = core;
            q->despacho = despacho;
            q->jid = jid;
            pthread_t hilo;
            pthread_create(&hilo, NULL, timer_quantum_thread, q);
            pthread_detach(hilo);
        }
    }
    return NULL;
}