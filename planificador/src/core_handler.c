#include "core_handler.h"

static void atender_core(t_core* core);
static void procesar_devolucion(t_core* core, t_list* args);
static void procesar_init_job(t_core* core, t_list* args);
static void desconectar_core(t_core* core);
static t_list* leer_tramos(t_list* args, int inicio_tramos, int cantidad);
static void retornar_direccion_core(int socket, op_code op, uint32_t direccion_retorno);


//---------------------SIEMPRE TOMAR EL MUTEX DE ESTADOS ANTES DE LLAMAR A LAS FUNCIONES---------------------------------

static t_core* buscar_core_por_id(int id){
    for(int i = 0; i<list_size(lista_cores); i++){
        t_core* c = list_get(lista_cores, i);
        if(c->identificador == id){
            return c;
        }
    }
    return NULL;
}

static void marcar_core_libre (t_core* c){
    c->ocupado = false;
    c->job_actual = NULL;
    sem_post(&sem_cores_libres);
}

//----------------------------------------MANEJO DE CONEXION CON EL CORE---------------------------------------

void* atender_cliente(void* arg){
    int sock = *((int*)arg);
    free(arg);

    int op = recibir_operacion(sock);
    if(op == -1) return NULL;
    t_list* args = recibir_paquete(sock);

    switch(op){
        case HANDSHAKE_CORE:{
            int id = *(int*)list_get(args, 0);
            log_info(loggerPLAN, "Modulo : Core %d", id);//de testeo
            list_destroy_and_destroy_elements(args, free);

            t_core* core = malloc(sizeof(t_core));
            core->socket = sock;
            core->ocupado = true; //lo marcamos como ocupado porque todavia no puede recibir nada hasta no habilitarse el socket de interrupciones
            core->socket_interrupt = -1;
            core->identificador = id;
            core->job_actual = NULL;
            core->servicio_pendiente = NULL;
            core->cola_servicio_pendiente = NULL;
            
            pthread_mutex_lock(&mutex_estados);
            list_add(lista_cores, core);
            pthread_mutex_unlock(&mutex_estados);

            enviar_op(sock, HANDSHAKE_OK);
            log_info(loggerPLAN, "Modulo : Core");
            atender_core(core);
            break;
        }
        case HANDSHAKE_CORE_INTERRUPT: {
            int id = *(int*)list_get(args, 0);
            list_destroy_and_destroy_elements(args, free);

            pthread_mutex_lock(&mutex_estados);
            t_core* core = buscar_core_por_id(id);
            if(core != NULL){
                core->socket_interrupt = sock;
                marcar_core_libre(core);
            }
            pthread_mutex_unlock(&mutex_estados);

            if(core != NULL){
                enviar_op(sock, HANDSHAKE_OK);
            }else{
                enviar_op(sock, HANDSHAKE_ERROR);
                close(sock);
            }
            break;
        }
        default:{
            log_warning(loggerPLAN, "Conexion Desconocida desde Core - op %d", op);
            list_destroy_and_destroy_elements(args, free);
            enviar_op(sock, HANDSHAKE_ERROR);
            close(sock);
            break;
        }
    }
    return NULL;
}

//------------------loops del core--------------------

static void atender_core(t_core* core){
    while(1){
        int op = recibir_operacion(core->socket);
        if(op == -1){
            desconectar_core(core);
            return;
        }
        t_list* args = recibir_paquete(core->socket);

        switch(op) {
            case CORE_PLAN_DEVOLVER_JOB:{
                procesar_devolucion(core, args);
                break;
            }
            case SYSCALL_INIT_JOB: {
                procesar_init_job(core, args);
                break;
            }
            case SYSCALL_EXIT: {
                break;
            }
            case SYSCALL_ALLOC:{
                uint32_t job_id = *(uint32_t*)list_get(args, 0);
                int tamanio = *(int*)list_get(args, 1);
                uint32_t direccion_retorno = 0;
                
                pthread_mutex_lock(&mutex_estados);
                t_job* job_recibido = buscar_job_por_id(job_id);
                pthread_mutex_unlock(&mutex_estados);

                if (job_recibido == NULL){
                    log_warning(loggerPLAN, "El job de id %u no existe", job_id);
                    enviar_op(core->socket, RESPUESTA_ERROR);
                    break;
                }

                if (!placa_solicitar_alloc(job_id, tamanio, &direccion_retorno)){
                    log_warning(loggerPLAN, "El job de id %u ha solicitado memoria pero placa no pudo asignarle", job_id);
                    pthread_mutex_lock(&mutex_estados);
                    job_recibido = buscar_job_por_id(job_id);
                    if (job_recibido != NULL) job_recibido->cant_syscalls++;
                    pthread_mutex_unlock(&mutex_estados);
                    enviar_op(core->socket, RESPUESTA_ERROR);
                    break;
                }
                
                pthread_mutex_lock(&mutex_estados);
                job_recibido = buscar_job_por_id(job_id);
                if(job_recibido != NULL){
                    job_recibido->cant_syscalls++;

                    t_asignacion_plan* asig = malloc(sizeof(t_asignacion_plan));
                    asig->direccion = direccion_retorno;
                    asig->tamanio = (uint32_t)tamanio;
                    list_add(job_recibido->asignaciones_memoria, asig);

                    job_recibido->memoria_dinamica_actual += (uint32_t)tamanio;
                    if (job_recibido->memoria_dinamica_actual > job_recibido->max_memoria_dinamica) {
                        job_recibido->max_memoria_dinamica = job_recibido->memoria_dinamica_actual;
                    }
                }
                pthread_mutex_unlock(&mutex_estados);

                log_info(loggerPLAN, "## (%u) - Envio Direccion Logica a Core", job_id);
                retornar_direccion_core(core->socket, PLAN_CORE_ALLOC_OK , direccion_retorno);
                break;
            }
            case SYSCALL_FREE:{
                uint32_t job_id = *(uint32_t*)list_get(args, 0);
                int direccion = *(int*)list_get(args, 1);

                pthread_mutex_lock(&mutex_estados);
                t_job* job_recibido = buscar_job_por_id(job_id);
                pthread_mutex_unlock(&mutex_estados);

                if (job_recibido == NULL){
                    log_warning(loggerPLAN, "El job de id %u no existe", job_id);
                    enviar_op(core->socket, RESPUESTA_ERROR);
                    break;
                }

                log_info(loggerPLAN, "## (%u) - Solicitó syscall: FREE", job_id);

                if (!placa_solicitar(PLAN_PLACA_LIBERAR_ESPACIO, job_id, NULL, direccion)){
                    log_warning(loggerPLAN, "El job de id %u ha solicitado libterar memoria en la direccion %d pero placa no pudo liberarla", job_id, direccion);
                    pthread_mutex_lock(&mutex_estados);
                    job_recibido = buscar_job_por_id(job_id);
                    if (job_recibido != NULL) job_recibido->cant_syscalls++;
                    pthread_mutex_unlock(&mutex_estados);
                    enviar_op(core->socket, RESPUESTA_ERROR);
                    break;
                }

                pthread_mutex_lock(&mutex_estados);
                job_recibido = buscar_job_por_id(job_id);
                if (job_recibido != NULL) {
                    job_recibido->cant_syscalls++;

                    for (int i = 0; i < list_size(job_recibido->asignaciones_memoria); i++) {
                        t_asignacion_plan* asig = list_get(job_recibido->asignaciones_memoria, i);
                        if (asig->direccion == (uint32_t)direccion) {
                            if (job_recibido->memoria_dinamica_actual >= asig->tamanio) {
                                job_recibido->memoria_dinamica_actual -= asig->tamanio;
                            } else {
                                job_recibido->memoria_dinamica_actual = 0;
                            }
                            list_remove_and_destroy_element(job_recibido->asignaciones_memoria, i, free);
                            break;
                        }
                    }
                }
                pthread_mutex_unlock(&mutex_estados);
                enviar_op(core->socket, PLAN_CORE_SYSCALL_OK);
                break;
            }
            case SYSCALL_LOAD_BATCH:{
                uint32_t job_id = *(uint32_t*)list_get(args, 0);
                char* nombre_archivo = string_duplicate((char*)list_get(args, 1));
                uint32_t tamano = *(uint32_t*)list_get(args, 2);
                int cant_tramos = *(int*)list_get(args, 3);

                pthread_mutex_lock(&mutex_estados);
                t_job* job_recibido = buscar_job_por_id(job_id);
                if (job_recibido == NULL){
                    pthread_mutex_unlock(&mutex_estados);
                    log_warning(loggerPLAN, "El job de id %u no existe", job_id);
                    free(nombre_archivo);
                    break;
                }
                job_recibido->cant_syscalls++;
                pthread_mutex_unlock(&mutex_estados);

                t_list* tramos = leer_tramos(args, 4, cant_tramos); // liberar cada tramo al terminar el servicio
                
                log_info(loggerPLAN, "## (%u) - Solicitó syscall: LOAD_BATCH", job_id);

                t_servicio* servicio_load = malloc(sizeof(t_servicio));
                servicio_load->jid = job_id;
                servicio_load->nombre_archivo = nombre_archivo; // liberar una vez que termina el servicio
                servicio_load->tamano_total = tamano;
                servicio_load->tramos = tramos;

                core->servicio_pendiente = servicio_load;
                core->cola_servicio_pendiente = &cola_loader;
                break;
            }
            case SYSCALL_LABEL:{
                uint32_t job_id = *(uint32_t*)list_get(args, 0);
                uint32_t tamano = *(uint32_t*)list_get(args, 1);
                int cant_tramos = *(int*)list_get(args, 2);

                pthread_mutex_lock(&mutex_estados);
                t_job* job_recibido = buscar_job_por_id(job_id);
                if (job_recibido == NULL){
                    pthread_mutex_unlock(&mutex_estados);
                    log_warning(loggerPLAN, "El job de id %u no existe", job_id);
                    break;
                }
                job_recibido->cant_syscalls++;
                pthread_mutex_unlock(&mutex_estados);

                t_list* tramos = leer_tramos(args, 3, cant_tramos); // liberar cada tramo al terminar el servicio

                log_info(loggerPLAN, "## (%u) - Solicitó syscall: LABEL", job_id);

                t_servicio* servicio_label = malloc(sizeof(t_servicio));
                servicio_label->jid = job_id;
                servicio_label->nombre_archivo = NULL;
                servicio_label->tamano_total = tamano;
                servicio_label->tramos = tramos;

                core->servicio_pendiente = servicio_label;
                core->cola_servicio_pendiente = &cola_labeler;
                break;
            }
            case SYSCALL_REPORT:{
                uint32_t job_id = *(uint32_t*)list_get(args, 0);
                uint32_t tamano = *(uint32_t*)list_get(args, 1);
                int cant_tramos = *(int*)list_get(args, 2);

                pthread_mutex_lock(&mutex_estados);
                t_job* job_recibido = buscar_job_por_id(job_id);
                if (job_recibido == NULL){
                    pthread_mutex_unlock(&mutex_estados);
                    log_warning(loggerPLAN, "El job de id %u no existe", job_id);
                    break;
                }
                job_recibido->cant_syscalls++;
                pthread_mutex_unlock(&mutex_estados);

                t_list* tramos = leer_tramos(args, 3, cant_tramos); // liberar cada tramo al terminar el servicio

                log_info(loggerPLAN, "## (%u) - Solicitó syscall: REPORT", job_id);

                t_servicio* servicio_log = malloc(sizeof(t_servicio));
                servicio_log->jid = job_id;
                servicio_log->nombre_archivo = NULL;
                servicio_log->tamano_total = tamano;
                servicio_log->tramos = tramos;

                core->servicio_pendiente = servicio_log;
                core->cola_servicio_pendiente = &cola_logger;
                break;
            }
            case SYSCALL_SAVE_CHECKPOINT:{
                uint32_t job_id = *(uint32_t*)list_get(args, 0);
                char* nombre_checkpoint = (char*)list_get(args, 1);
                uint32_t tamano = *(uint32_t*)list_get(args, 2);
                (void)tamano;
                int cant_tramos = *(int*)list_get(args, 3);

                pthread_mutex_lock(&mutex_estados);
                t_job* job_recibido = buscar_job_por_id(job_id);
                if (job_recibido == NULL){
                    pthread_mutex_unlock(&mutex_estados);
                    log_warning(loggerPLAN, "El job de id %u no existe", job_id);
                    break;
                }
                job_recibido->cant_syscalls++;
                pthread_mutex_unlock(&mutex_estados);

                t_list* tramos = leer_tramos(args, 4, cant_tramos);

                if (!enviar_operacion_checkpoint_storage(PLAN_STOR_GUARDAR_CHECKPOINT, nombre_checkpoint, tramos, job_id)){
                    log_warning(loggerPLAN, "El job de id %u ha solicitado guardar el Checkpoint %s pero no se pudo", job_id, nombre_checkpoint);
                    list_destroy_and_destroy_elements(tramos, free);
                    break;
                }

                log_info(loggerPLAN, "## (%u) - Solicitó syscall: SAVE CHECKPOINT", job_id);
                list_destroy_and_destroy_elements(tramos, free);
                break;
            }
            case SYSCALL_LOAD_CHECKPOINT:{
                uint32_t job_id = *(uint32_t*)list_get(args, 0);
                char* nombre_checkpoint = (char*)list_get(args, 1);
                uint32_t tamano = *(uint32_t*)list_get(args, 2);
                (void)tamano;
                int cant_tramos = *(int*)list_get(args, 3);

                pthread_mutex_lock(&mutex_estados);
                t_job* job_recibido = buscar_job_por_id(job_id);
                if (job_recibido == NULL){
                    pthread_mutex_unlock(&mutex_estados);
                    log_warning(loggerPLAN, "El job de id %u no existe", job_id);
                    break;
                }
                job_recibido->cant_syscalls++;
                pthread_mutex_unlock(&mutex_estados);

                t_list* tramos = leer_tramos(args, 4, cant_tramos);

                if (!enviar_operacion_checkpoint_storage(PLAN_STOR_CARGAR_CHECKPOINT, nombre_checkpoint, tramos, job_id)){
                    log_warning(loggerPLAN, "El job de id %u ha solicitado cargar el Checkpoint %s pero no se pudo", job_id, nombre_checkpoint);
                    list_destroy_and_destroy_elements(tramos, free);
                    break;
                }

                log_info(loggerPLAN, "## (%u) - Solicitó syscall: LOAD CHECKPOINT", job_id);
                list_destroy_and_destroy_elements(tramos, free);
                break;
            }
            case SYSCALL_DELETE_CHECKPOINT:{
                uint32_t job_id = *(uint32_t*)list_get(args, 0);
                char* nombre_checkpoint = (char*)list_get(args, 1);

                pthread_mutex_lock(&mutex_estados);
                t_job* job_recibido = buscar_job_por_id(job_id);
                if (job_recibido == NULL){
                    pthread_mutex_unlock(&mutex_estados);
                    log_warning(loggerPLAN, "El job de id %u no existe", job_id);
                    break;
                }
                job_recibido->cant_syscalls++;
                pthread_mutex_unlock(&mutex_estados);

                if (!enviar_eliminar_checkpoint_storage(nombre_checkpoint, job_id)){
                    log_warning(loggerPLAN, "El job de id %u ha solicitado borrar el Checkpoint %s pero no se pudo", job_id, nombre_checkpoint);
                    break;
                }

                log_info(loggerPLAN, "## (%u) - Solicitó syscall: DELETE CHECKPOINT", job_id);
                break;
            }
            default: {
                log_warning(loggerPLAN, "Operacion recibida del Core desconocida: %d", op);
                break;
            }
        }
        list_destroy_and_destroy_elements(args, free);
    }
}

static void procesar_devolucion(t_core* core, t_list* args){
    uint32_t jid = *(uint32_t*)list_get(args, 0);
    uint32_t motivo = *(uint32_t*)list_get(args, 1);
    t_registros registros;
    registros.PC = *(uint32_t*)list_get(args, 2);
    registros.P0 = *(uint32_t*)list_get(args, 3);
    registros.P1 = *(uint32_t*)list_get(args, 4);
    registros.P2 = *(uint32_t*)list_get(args, 5);
    registros.P3 = *(uint32_t*)list_get(args, 6);
    registros.P4 = *(uint32_t*)list_get(args, 7);
    registros.P5 = *(uint32_t*)list_get(args, 8);
    registros.AX = *(uint32_t*)list_get(args, 9);
    registros.BX = *(uint32_t*)list_get(args, 10);
    registros.CX = *(uint32_t*)list_get(args, 11);
    registros.DX = *(uint32_t*)list_get(args, 12);
    registros.E1 = *(uint32_t*)list_get(args, 13);
    registros.E2 = *(uint32_t*)list_get(args, 14);
    registros.E3 = *(uint32_t*)list_get(args, 15);

    bool termino = false;
    bool hubo_page_fault = false;
    int nro_pagina = -1;

    pthread_mutex_lock(&mutex_estados);
    t_job* job = core->job_actual;
    if(job == NULL || job->jid != jid) {
        pthread_mutex_unlock(&mutex_estados);
        log_error(loggerPLAN, "Devolucion inconsistente del JOB: %u", jid);
        return;
    }

    job->registros = registros;

    if (motivo != MOTIVO_EXIT_JOB && motivo != MOTIVO_ERROR_ALLOC) {
        actualizar_estimacion(job);
    }

    if(motivo == MOTIVO_EXIT_JOB) {
        log_info(loggerPLAN, "## (%u) - Solicitó syscall: EXIT", jid);
        job->cant_syscalls++;
        cambiar_estado_locked(job, JOB_EXIT);
        termino = true;
    }
    else if(motivo == MOTIVO_FIN_QUANTUM) {
        log_info(loggerPLAN, "## (%u) - Desalojado por fin de quantum", jid);
        cambiar_estado_locked(job, JOB_READY);
        sem_post(&sem_ready);
    } 
    else if(motivo == MOTIVO_SYSCALL_BLOQ) {
        if (core->servicio_pendiente == NULL){
            log_error(loggerPLAN, "## (%u) - No hay servicio encolado", jid);
            cambiar_estado_locked(job, JOB_READY);
            core->cola_servicio_pendiente = NULL;
            sem_post(&sem_ready);
        }
        else if (core->cola_servicio_pendiente == NULL){
            log_error(loggerPLAN, "## (%u) - No hay cola para el servicio encolado", jid);
            list_destroy_and_destroy_elements(core->servicio_pendiente->tramos, free);
            free(core->servicio_pendiente->nombre_archivo);
            free(core->servicio_pendiente);
            core->servicio_pendiente = NULL;
            cambiar_estado_locked(job, JOB_READY);
            sem_post(&sem_ready);
        } else {
            cambiar_estado_locked(job, JOB_BLOCK);
            encolar_servicio(core->cola_servicio_pendiente, core->servicio_pendiente);
            core->servicio_pendiente = NULL;
            core->cola_servicio_pendiente = NULL;
        }
    }
    else if(motivo == MOTIVO_PAGE_FAULT){
        nro_pagina = *(int*)list_get(args, 16);

        log_info(loggerPLAN, "## (%u) - Page Fault", jid);
        job->cant_page_faults++;
        cambiar_estado_locked(job, JOB_BLOCK);
        hubo_page_fault = true;
    }
    else if(motivo == MOTIVO_ERROR_ALLOC) {
        cambiar_estado_locked(job, JOB_EXIT);
        termino = true;
    }
    else {
        log_error(loggerPLAN, "## (%u) - Motivo de devolucion desconocido", jid);
        cambiar_estado_locked(job, JOB_READY);
        sem_post(&sem_ready);
    }

    marcar_core_libre(core);
    pthread_mutex_unlock(&mutex_estados);

    if(hubo_page_fault){
        if (placa_solicitar(PLAN_PLACA_CARGAR_PAGINA, jid, NULL, nro_pagina)){
            pthread_mutex_lock(&mutex_estados);
            cambiar_estado_locked(job, JOB_READY);
            sem_post(&sem_ready);
            pthread_mutex_unlock(&mutex_estados);
        } else {
            log_warning(loggerPLAN, "El job de id %u ha solicitado cargar la pagina %d pero placa no pudo cargarla. Finaliza el job", jid, nro_pagina);
            pthread_mutex_lock(&mutex_estados);
            cambiar_estado_locked(job, JOB_EXIT);
            pthread_mutex_unlock(&mutex_estados);
            termino = true;
        }
    }

    if(termino){
        if(motivo == MOTIVO_EXIT_JOB) loguear_fin_job(job, "EXIT");
        else if(motivo == MOTIVO_PAGE_FAULT) loguear_fin_job(job, "ERROR_PAGE_FAULT");
        else if(motivo == MOTIVO_ERROR_ALLOC) loguear_fin_job(job, "ERROR_ALLOC");
        placa_solicitar(PLAN_PLACA_FINALIZAR_JOB, jid, NULL, -1);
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
    
}

static void procesar_init_job(t_core* core, t_list* args){
    uint32_t jid = *(uint32_t*)list_get(args, 0);
    char* path = (char*)list_get(args, 1);

    log_info(loggerPLAN, "## (%u) - Solicitó syscall: INIT_JOB", jid);

    pthread_mutex_lock(&mutex_estados);
    if(core->job_actual != NULL){
        core->job_actual->cant_syscalls++;
    }
    pthread_mutex_unlock(&mutex_estados);

    t_job* job = crear_job(path);
    if (job == NULL) {
        log_error(loggerPLAN, "El Job %u no pudo crear un nuevo Job desde %s", jid, path);
        enviar_op(core->socket, RESPUESTA_ERROR);
        return;
    }
    enviar_op(core->socket, PLAN_CORE_SYSCALL_OK);
}

static void desconectar_core(t_core* core){
    bool volver_a_ready = false;
    uint32_t jid_a_deslockear = 0;

    pthread_mutex_lock(&mutex_estados);
    list_remove_element(lista_cores, core);
    if(!core->ocupado){
        sem_trywait(&sem_cores_libres); // estaba liberando un core libre cuando en readlidad estaba ocupado
    }else if(core->job_actual != NULL){
        actualizar_estimacion(core->job_actual);
        jid_a_deslockear = core->job_actual->jid;
        cambiar_estado_locked(core->job_actual, JOB_READY); // llevamos el job a ready
        core->job_actual = NULL;
        core->ocupado = false;
        volver_a_ready = true;
    }
    pthread_mutex_unlock(&mutex_estados);

    if(volver_a_ready){
        placa_solicitar(PLAN_PLACA_DESLOCK_PAGINAS, jid_a_deslockear, NULL, -1);
        sem_post(&sem_ready);
    }
    if(core->socket_interrupt != -1) close(core->socket_interrupt);
    log_info(loggerPLAN, "## Core desconectado : %d", core->identificador);
    // podriamos hacer un free(core), pero si llega a haber algun timer de quantum con su puntero podria generar algun fallo
    // hay q resolver ese memory leak mas adelante
}

static t_list* leer_tramos(t_list* args, int inicio_tramos, int cantidad){
    t_list* retorno = list_create();
    for(int i = 0; i < cantidad; i++){
        t_tramo* tramo = malloc(sizeof(t_tramo)); //liberar cuando termina el servicio
        tramo->direccion_fisica = *(uint32_t*)list_get(args, inicio_tramos + (2*i));
        tramo->tamano = *(uint32_t*)list_get(args, inicio_tramos + 1 + (2*i));
        list_add(retorno, tramo);
    }
    return retorno;
}

void retornar_direccion_core(int socket, op_code op, uint32_t direccion_retorno){
    t_paquete* paquete = crear_paquete(op);
    agregar_a_paquete(paquete, &direccion_retorno, sizeof(uint32_t));
    enviar_paquete(paquete, socket);
    eliminar_paquete(paquete);
}

bool enviar_operacion_checkpoint_storage(op_code op, char* nombre_checkpoint, t_list* tramos, uint32_t job_id){
    pthread_mutex_lock(&mutex_storage);
    t_paquete* paquete = crear_paquete(op);
    agregar_a_paquete(paquete, &job_id, sizeof(uint32_t));
    agregar_a_paquete(paquete, nombre_checkpoint, strlen(nombre_checkpoint) + 1);
    
    int cant_tramos = list_size(tramos);
    agregar_a_paquete(paquete, &cant_tramos, sizeof(int));
    for (int i = 0; i < cant_tramos; i++) {
        t_tramo* tramo = list_get(tramos, i);
        agregar_a_paquete(paquete, &tramo->direccion_fisica, sizeof(uint32_t));
        agregar_a_paquete(paquete, &tramo->tamano, sizeof(uint32_t));
    }
    
    enviar_paquete(paquete, storage->socket);
    eliminar_paquete(paquete);

    int respuesta = recibir_operacion(storage->socket);
    if(respuesta != -1) list_destroy_and_destroy_elements(recibir_paquete(storage->socket), free);
    if(respuesta != STOR_PLAN_RESPUESTA_OK) log_error(loggerPLAN, "El Storage no confirmó op %d del Job %u", op, job_id);
    pthread_mutex_unlock(&mutex_storage);
    
    return (respuesta == STOR_PLAN_RESPUESTA_OK);
}

bool enviar_eliminar_checkpoint_storage(char* nombre_checkpoint, uint32_t job_id){
    pthread_mutex_lock(&mutex_storage);
    t_paquete* paquete = crear_paquete(PLAN_STOR_ELIMINAR_CHECKPOINT);
    agregar_a_paquete(paquete, &job_id, sizeof(uint32_t));
    agregar_a_paquete(paquete, nombre_checkpoint, strlen(nombre_checkpoint) + 1);
    
    enviar_paquete(paquete, storage->socket);
    eliminar_paquete(paquete);

    int respuesta = recibir_operacion(storage->socket);
    if(respuesta != -1) list_destroy_and_destroy_elements(recibir_paquete(storage->socket), free);
    if(respuesta != STOR_PLAN_RESPUESTA_OK) log_error(loggerPLAN, "El Storage no confirmó op %d del Job %u", PLAN_STOR_ELIMINAR_CHECKPOINT, job_id);
    pthread_mutex_unlock(&mutex_storage);
    
    return (respuesta == STOR_PLAN_RESPUESTA_OK);
}