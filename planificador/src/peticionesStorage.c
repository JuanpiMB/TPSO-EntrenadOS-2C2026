#include "peticionesStorage.h"

// FUNCIONES AUXILIARES

bool enviar_eliminar_checkpoint_storage(char* nombre_checkpoint){
    pthread_mutex_lock(&mutex_storage);
    t_paquete* paquete = crear_paquete(PLAN_STOR_ELIMINAR_CHECKPOINT);
    agregar_a_paquete(paquete, nombre_checkpoint, strlen(nombre_checkpoint) + 1);
    
    enviar_paquete(paquete, storage->socket);
    eliminar_paquete(paquete);

    int respuesta = recibir_operacion(storage->socket);
    t_list* args = recibir_paquete(storage->socket);
    list_destroy_and_destroy_elements(args, free);
    if(respuesta == STOR_PLAN_NO_EXISTE) log_error(loggerPLAN, "El Storage informo que no existe el checkpoint de nombre %s", nombre_checkpoint);
    pthread_mutex_unlock(&mutex_storage);
    
    return (respuesta == STOR_PLAN_RESPUESTA_OK);
}

bool enviar_guardar_checkpoint_storage(char* nombre_checkpoint, uint32_t tamano, void* buffer){
    pthread_mutex_lock(&mutex_storage);
    t_paquete* paquete = crear_paquete(PLAN_STOR_GUARDAR_CHECKPOINT);
    agregar_a_paquete(paquete, nombre_checkpoint, strlen(nombre_checkpoint) + 1);
    agregar_a_paquete(paquete, &tamano, sizeof(uint32_t));
    agregar_a_paquete(paquete, buffer, tamano);
    
    enviar_paquete(paquete, storage->socket);
    eliminar_paquete(paquete);

    int respuesta = recibir_operacion(storage->socket);
    t_list* args = recibir_paquete(storage->socket);
    list_destroy_and_destroy_elements(args, free);
    if(respuesta == STOR_PLAN_SIN_ESPACIO) log_error(loggerPLAN, "El Storage no pudo guardar checkpoint %s. No hay espacio", nombre_checkpoint);
    pthread_mutex_unlock(&mutex_storage);
    
    return (respuesta == STOR_PLAN_RESPUESTA_OK);
}

void* enviar_cargar_checkpoint_storage(char* nombre_checkpoint, uint32_t* tamano_checkpoint){
    pthread_mutex_lock(&mutex_storage);
    t_paquete* paquete = crear_paquete(PLAN_STOR_CARGAR_CHECKPOINT);
    agregar_a_paquete(paquete, nombre_checkpoint, strlen(nombre_checkpoint) + 1);
    
    enviar_paquete(paquete, storage->socket);
    eliminar_paquete(paquete);

    int respuesta = recibir_operacion(storage->socket);
    if(respuesta == STOR_PLAN_NO_EXISTE) log_error(loggerPLAN, "El Storage no encontro el checkpoint de nombre %s", nombre_checkpoint);
    
    void* retorno = NULL;
    t_list* args = recibir_paquete(storage->socket);
    if(respuesta == STOR_PLAN_RESPUESTA_DATOS) {
        *tamano_checkpoint = *(uint32_t*) list_get(args, 0);
        retorno = list_remove(args, 1);
    }
    list_destroy_and_destroy_elements(args, free);
    pthread_mutex_unlock(&mutex_storage);
    return retorno;
}


// FINALIZACION
void destruir_peticion(void* elem){
    if (elem != NULL){
        t_peticion_storage* peticion = (t_peticion_storage*) elem;
        free(peticion->nombre_checkpoint);
        if (peticion->tramos != NULL){
            list_destroy_and_destroy_elements(peticion->tramos, free);
        }
        free(peticion);
    }
}

static void finalizar_peticion(t_peticion_storage* peticion){
    placa_solicitar(PLAN_PLACA_DESLOCK_PAGINAS, peticion->jid, NULL, -1);
    log_info(loggerPLAN, "## (%u) - Deslockeo de páginas", peticion->jid);

    finalizar_cola_bloq("Storage", peticion->jid);

    destruir_peticion(peticion);
}

// EJECUCION DE PETICIONES A STORAGE
bool ejecutar_peticion_storage(t_peticion_storage* peticion){
    bool bool_terminar_job = false;
    switch (peticion->op) {
        case PLAN_STOR_ELIMINAR_CHECKPOINT: {
            enviar_eliminar_checkpoint_storage(peticion->nombre_checkpoint);
            break;
        }
        case PLAN_STOR_GUARDAR_CHECKPOINT: {
            void* buffer = malloc(peticion->tamano_total);
            int offset = 0;
            bool lectura_exitosa = true;

            for (int i = 0; i < list_size(peticion->tramos); i++){
                t_tramo* tramo = list_get(peticion->tramos, i);
                void* buffer_temp = placa_leer_memoria(peticion->jid, tramo->direccion_fisica, tramo->tamano);
                if (buffer_temp != NULL) {
                    memcpy((char*)buffer + offset, (char*)buffer_temp, tramo->tamano);
                    offset += tramo->tamano;
                } else {
                    log_error(loggerPLAN, "No se pudo leer en memoria la direccion fisica %u del Job %u", tramo->direccion_fisica, peticion->jid);
                    bool_terminar_job = true;
                    lectura_exitosa = false;
                    break;
                }
                free(buffer_temp);
            }
            
            if (lectura_exitosa) bool_terminar_job = !(enviar_guardar_checkpoint_storage(peticion->nombre_checkpoint, peticion->tamano_total, buffer));
            free(buffer);
            break;
        }
        case PLAN_STOR_CARGAR_CHECKPOINT: {
            uint32_t tamano_lectura = 0;
            void* lectura = enviar_cargar_checkpoint_storage(peticion->nombre_checkpoint, &tamano_lectura);
            
            if (lectura != NULL){
                if (peticion->tamano_total == tamano_lectura){
                    int offset_lectura = 0; // sirve para saber que porcion del string ya escribimos
                    for( int i = 0; i < list_size(peticion->tramos) ; i++){
                        t_tramo* tramo = list_get(peticion->tramos, i);
                        if (!placa_escribir_memoria(peticion->jid, tramo->direccion_fisica, tramo->tamano, (char*)lectura + offset_lectura)){
                            log_error(loggerPLAN, "No se pudo escribir en memoria la direccion fisica %u del Job %u", tramo->direccion_fisica, peticion->jid);
                            bool_terminar_job = true;
                            break;
                        }
                        offset_lectura += tramo->tamano;
                    }
                } else {
                    log_error(loggerPLAN, "Tamano esperado = %u, y tamano leido = %u", peticion->tamano_total, tamano_lectura);
                    bool_terminar_job = true;
                }
            } else {
                log_error(loggerPLAN, "Hubo un error en la lectura del checkpoint en storage");
                bool_terminar_job = true;
            }

            free(lectura);
            break;
        }
    }
    return bool_terminar_job;
}

// HILO DE STORAGE
void* hilo_storage(void* arg){
    (void)arg;
    bool bool_terminar_job = false;
    while(1){
        t_peticion_storage* peticion = cola_bloq_desencolar(&cola_storage);
        log_info(loggerPLAN, "## (%u) - Peticion a Storage. Operacion: %o Nombre Checkpoint: %s", peticion->jid, peticion->op, peticion->nombre_checkpoint);
        bool_terminar_job = ejecutar_peticion_storage(peticion);
        if (!bool_terminar_job){
            finalizar_peticion(peticion);
        } else {
            pthread_mutex_lock(&mutex_estados);
            t_job* job = buscar_job_por_id(peticion->jid);
            
            if (job == NULL){
                log_warning(loggerPLAN, "Error al encontrar el job asociado a la peticion");
                pthread_mutex_unlock(&mutex_estados);
            } else {
                cambiar_estado_locked(job, JOB_EXIT);
                pthread_mutex_unlock(&mutex_estados);
                if (peticion->op == PLAN_STOR_CARGAR_CHECKPOINT) finalizar_job(job, "ERROR_LOAD_CHECKPOINT");
                else if (peticion->op == PLAN_STOR_GUARDAR_CHECKPOINT) finalizar_job(job, "ERROR_SAVE_CHECKPOINT");
                else finalizar_job(job, "ERROR_SERVICIO_GENERICO");
            }

            destruir_peticion(peticion);
        }
    }
    return NULL;
} 