#include "job.h"

static uint32_t contador_jid = 0; // Variable para asignar el próximo JID disponible
pthread_mutex_t mutex_jid = PTHREAD_MUTEX_INITIALIZER; // Mutex para el acceso a contador de jid

uint32_t siguiente_jid(){//REVISAR ESTA MAL
    pthread_mutex_lock(&mutex_jid);
    uint32_t jid = contador_jid++; // Lo sumamos si o si porque el 0 es el JOB incial
    pthread_mutex_unlock(&mutex_jid);
    return jid;
}

const char* estado_str(t_estado_job estado) {
    switch (estado) {
        case JOB_NEW: return "NEW";
        case JOB_READY: return "READY";
        case JOB_EXEC: return "EXEC";
        case JOB_BLOCK: return "BLOCK";
        case JOB_EXIT: return "EXIT";
        default: return "UNKNOWN";
    }
    return "Estado DESCONOCIDO";
}

// ANTES DE LLAMAR A ESTA FUNCION, ES NECESARIO E INDISPLENSABLE QUE SE LO LLAME CON EL MUTEX YA TOMADO, PORQUE ES EL UNICO QUE HAY PARA TODAS LAS LISTAS DE ESTADOS
void cambiar_estado_locked(t_job* job, t_estado_job nuevo){
    int64_t ahora = ahora_ms();
    int64_t tiempo_diferencia = ahora - job->ultimo_cambio_estado;
    if (job->estado == JOB_NEW){
        job->tiempo_espera_new += tiempo_diferencia;
    }
    if(job->estado == JOB_READY){
        job->tiempo_espera_ready += tiempo_diferencia;
    }

    log_info(loggerPLAN, "## (%u) Pasa del estado %s al estado %s", job->jid, estado_str(job->estado), estado_str(nuevo));

    list_remove_element(colas[job->estado], job);  
    list_add(colas[nuevo], job);       
    if(nuevo == JOB_EXEC && job->estado == JOB_READY){
        job->cant_transiciones_ready_exec++;
        job->nro_despacho++;
    }

    if(nuevo == JOB_READY) job->arribo = ahora; //es para HRRN
    job->estado = nuevo;
    job->ultimo_cambio_estado = ahora;
}


// Solicita algo a la placa, y espera la respuesta. IMPORTANTE: Cuando la placa confirme algo TIENE QUE RESPONDER CON "RESPUESTA_OK" sino el plani queda bloqueado ahi
bool placa_solicitar(op_code op, uint32_t jid, char* path, int parametro){//parametro puede ser el tamaño de alloc o el numero de pagina al cargar paginas
    
    pthread_mutex_lock(&mutex_placa);
    t_paquete* paquete = crear_paquete(op);
    agregar_a_paquete(paquete, &jid, sizeof(uint32_t));
    if (path != NULL) agregar_a_paquete(paquete, path, strlen(path) + 1);
    if (parametro > -1) agregar_a_paquete(paquete, &parametro, sizeof(int));
    
    enviar_paquete(paquete, placa->socket);
    eliminar_paquete(paquete);

    int respuesta = recibir_operacion(placa->socket);
    if(respuesta != -1) list_destroy_and_destroy_elements(recibir_paquete(placa->socket), free);
    if(respuesta != PLACA_PLAN_RESPUESTA_OK) log_error(loggerPLAN, "La Placa no confirmó op %d del Job %u", op, jid);
    pthread_mutex_unlock(&mutex_placa);
    
    return (respuesta == PLACA_PLAN_RESPUESTA_OK);
}

// funcion placa_solicitar pero que para llamarla es necesario tener el mutex placa tomado previamente, para poder componerlo con otras funciones que usan el mismo mutex
bool placa_solicitar_locked(op_code op, uint32_t jid, char* path, int parametro){//parametro puede ser el tamaño de alloc o el numero de pagina al cargar paginas
    t_paquete* paquete = crear_paquete(op);
    agregar_a_paquete(paquete, &jid, sizeof(uint32_t));
    if (path != NULL) agregar_a_paquete(paquete, path, strlen(path) + 1);
    if (parametro > -1) agregar_a_paquete(paquete, &parametro, sizeof(int));
    enviar_paquete(paquete, placa->socket);
    eliminar_paquete(paquete);

    /*int respuesta = recibir_operacion(placa->socket);
    if(respuesta != -1) list_destroy_and_destroy_elements(recibir_paquete(placa->socket), free);
    if(respuesta != PLACA_PLAN_RESPUESTA_DATOS) log_error(loggerPLAN, "La Placa no confirmó op %d del Job %u", op, jid);
    return (respuesta == PLACA_PLAN_RESPUESTA_DATOS);*/
    return true;
}

t_job* crear_job(char* path){
    
    t_job* job = calloc(1, sizeof(t_job));
    job->jid = siguiente_jid();
    job->estado = JOB_NEW;
    job->path = strdup(path);
    job->estimacion_prox_rafaga = configPLAN->estimacion_inicial;
    job->tiempo_inicio = job->ultimo_cambio_estado = ahora_ms();
    job->asignaciones_memoria = list_create();

    if (!placa_solicitar(PLAN_PLACA_CREAR_JOB, job->jid, job->path, -1)) {
        log_warning(loggerPLAN, "Error al crear el job de job id %u", job->jid);
        free(job->path);
        free(job);
        return NULL;
    }
    
    char* jid_str = string_itoa(job->jid);

    pthread_mutex_lock(&mutex_estados);
    dictionary_put(diccionario_job, jid_str, job);
    list_add(colas[JOB_NEW], job);
    pthread_mutex_unlock(&mutex_estados);

    free(jid_str);

    log_info(loggerPLAN, "## (%u) Se crea el Job - Estado: NEW", job->jid);
    sem_post(&sem_new);
    return job;
}

static void loguear_fin_job(t_job* job, const char* motivo) {
    log_info(loggerPLAN,
        "## (%u) finalizó su ejecución con motivo de %s. Estadísticas: "
        "Tiempo total: %ld ms - Espera READY: %ld ms - Espera NEW: %ld ms - "
        "Memoria máx: %u - Syscalls: %u - Page Faults: %u - READY->EXEC: %u",
        job->jid, motivo,
        (long)(ahora_ms() - job->tiempo_inicio),
        (long)job->tiempo_espera_ready, (long)job->tiempo_espera_new,
        job->max_memoria_dinamica, job->cant_syscalls,
        job->cant_page_faults, job->cant_transiciones_ready_exec);
}

void finalizar_job(t_job* job, const char* motivo){
    loguear_fin_job(job, motivo);
    placa_solicitar(PLAN_PLACA_FINALIZAR_JOB, job->jid, NULL, -1);
    char* jid_str = string_itoa(job->jid);
    pthread_mutex_lock(&mutex_estados);
    list_remove_element(colas[JOB_EXIT], job);
    dictionary_remove(diccionario_job, jid_str);
    pthread_mutex_unlock(&mutex_estados);
    list_destroy_and_destroy_elements(job->asignaciones_memoria, free);
    free(job->path);
    free(job);
    free(jid_str);
    sem_post(&sem_multiprogramacion);
}

// NO OLVIDARSE DE TOMAR EL MUTEX DE ESTADOS ANTES DE LLAMAR A ESTA FUNCION!!!!!!!
t_job* buscar_job_por_id(int job_id){
    char* jid_str = string_itoa(job_id);
    t_job* job = dictionary_get(diccionario_job, jid_str);
    free(jid_str);
    return job;
}

void escribir_memoria_job(char* texto, int direccion_fisica){
    //implementar
}

bool placa_solicitar_alloc(uint32_t job_id, int tamanio, uint32_t* direccion_retorno){
    bool exito = false;
    uint32_t direccion_paquete;
    pthread_mutex_lock(&mutex_placa);

    if (placa_solicitar_locked(PLAN_PLACA_ASIGNAR_ESPACIO, job_id, NULL, tamanio)){           
        int resultado_operacion = recibir_operacion(placa->socket);
        if (resultado_operacion != -1){
            t_list* paquete = recibir_paquete(placa->socket);
            
            if (resultado_operacion == PLACA_PLAN_RESPUESTA_DATOS){
                direccion_paquete = *(uint32_t*)list_get(paquete, 0);
                *direccion_retorno = direccion_paquete;
                exito = true;
            } else if (resultado_operacion == PLACA_PLAN_SIN_ESPACIO){
                log_warning (loggerPLAN, "## (%u) - Placa no dispone del espacio solicitado de %d bytes", job_id, tamanio);
            } 
            else log_error(loggerPLAN, "## (%u) - Respuesta inesperada de la Placa al ALLOC: op %d", job_id, resultado_operacion);
            
            list_destroy_and_destroy_elements(paquete, free);
        }
    }
    pthread_mutex_unlock(&mutex_placa);
    return exito;
}

bool placa_escribir_memoria(uint32_t jid, uint32_t direccion_fisica, uint32_t tamano, void* buffer){
    pthread_mutex_lock(&mutex_placa);
    t_paquete* paquete = crear_paquete(PLAN_PLACA_ESCRIBIR);

    agregar_a_paquete(paquete, &jid, sizeof(uint32_t));
    agregar_a_paquete(paquete, &direccion_fisica, sizeof(uint32_t));
    agregar_a_paquete(paquete, &tamano, sizeof(uint32_t));
    agregar_a_paquete(paquete, buffer, tamano); // buffer no va con & pq ya es un puntero

    enviar_paquete(paquete, placa->socket);
    eliminar_paquete(paquete);
    
    int respuesta = recibir_operacion(placa->socket);
    if(respuesta != -1){
        t_list* valores = recibir_paquete(placa->socket);
        list_destroy_and_destroy_elements(valores, free);
    }

    pthread_mutex_unlock(&mutex_placa);

    if(respuesta != PLACA_PLAN_RESPUESTA_OK){
        log_error(loggerPLAN, "La placa no confirmo la escritura del job: %u", jid);
        return false;
    }

    log_info(loggerPLAN, "## (%u) - Escritura - Dirección Física: %u - Tamaño: %u", jid, direccion_fisica, tamano);
    return true;
}

void* placa_leer_memoria(uint32_t jid, uint32_t direccion_fisica, int tamano){
    pthread_mutex_lock(&mutex_placa);

    t_paquete* paquete = crear_paquete(PLAN_PLACA_LEER);
    agregar_a_paquete(paquete, &jid, sizeof(uint32_t));
    agregar_a_paquete(paquete, &direccion_fisica, sizeof(uint32_t));
    agregar_a_paquete(paquete, &tamano, sizeof(int));

    enviar_paquete(paquete, placa->socket);
    eliminar_paquete(paquete);

    int respuesta = recibir_operacion(placa->socket);
    void* datos_leidos = NULL;

    if(respuesta == PLACA_PLAN_RESPUESTA_DATOS){
        t_list* paquete_recibido = recibir_paquete(placa->socket);
        void* payload = list_get(paquete_recibido, 0);

        datos_leidos = malloc(tamano);
        memcpy(datos_leidos, payload, tamano);
        log_info(loggerPLAN, "## (%u) - Lectura - Dirección Física: %u - Tamaño: %d", jid, direccion_fisica, tamano);

        list_destroy_and_destroy_elements(paquete_recibido, free);
    }
    else{
        if(respuesta != -1){
            t_list* vacio = recibir_paquete(placa->socket);
            list_destroy_and_destroy_elements(vacio, free);
        }
        log_error(loggerPLAN, "Error al leer memoria de la Placa para el Job: %u", jid);
    }
    pthread_mutex_unlock(&mutex_placa);

    return datos_leidos;
}