#include "core_handler.h"

static void atender_core(t_core* core);
static void procesar_devolucion(t_core* core, t_list* args);
static void procesar_init_job(t_core* core, t_list* args);
static void desconectar_core(t_core* core);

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
            list_destroy_and_destroy_elements(args, free);

            t_core* core = malloc(sizeof(t_core));
            core->socket = sock;
            core->ocupado = true; //lo marcamos como ocupado porque todavia no puede recibir nada hasta no habilitarse el socket de interrupciones
            core->socket_interrupt = -1;
            core->identificador = id;
            core->job_actual = NULL;
            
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
            case CORE_PLAN_PAGE_FAULT:{
                int job_id = *(int*)list_get(args, 0);
                int nro_pagina = *(int*)list_get(args, 1);
                list_destroy_and_destroy_elements(args, free);

                t_job* job = buscar_job_por_id(job_id);
                pthread_mutex_lock(&mutex_estados);
                cambiar_estado_lock(job, BLOCK);
                pthread_mutex_unlock(&mutex_estados);
                placa_solicitar(PLAN_PLACA_CARGAR_PAGINA, job_id, nro_pagina);
            }
            case SYSCALL_ALLOC:{
                int job_id = *(int*)list_get(args, 0);
                int direccion = *(int*)list_get(args, 1);
                int tamanio = *(int*)list_get(args, 2);
                placa_solicitar(PLAN_PLACA_ASIGNAR_ESPACIO, job_id, direccion);
                int direccion_retorno = -1;//revisar si no es responsabilidad del placa handler. tambien revisar el chequeo no bloqueante
                while(direccion_retorno < 0){
                    sleep(1);
                    if (recibir_operacion(placa->socket) == PLAN_PLACA_ASIGNAR_ESPACIO){
                        t_list* retorno = recibir_paquete(placa->socket);
                        direccion_retorno = *(int*)list_get(retorno, 0);
                    }
                }
                retornar_direccion_core(core->socket, RETORNO_DIRECCION, direccion_retorno);
            }
            case SYSCALL_FREE:{
                int job_id = *(int*)list_get(args, 0);
                int direccion = *(int*)list_get(args, 1);
                placa_solicitar(PLAN_PLACA_LIBERAR_ESPACIO, job_id, direccion);
            }
            case SYSCALL_LOAD_BATCH:{
                char nombre_archivo = *(char*)list_get(args, 0);
                int tamano = *(int*)list_get(args, 1);
                int direccion_fisica = *(int*)list_get(args, 2);

                t_servicio* servicio_load;
                servicio_load->tipo_servicio = SERV_LOADER;
                servicio_load->nombre_archivo = nombre_archivo;
                servicio_load->tamano = tamano;
                servicio_load->direccion_fisica = direccion_fisica;

                encolar_servicio(servicio_load);
            }
            case SYSCALL_LABEL:{
                int tamano = *(int*)list_get(args, 0);
                int direccion_fisica = *(int*)list_get(args, 1);

                t_servicio* servicio_label;
                servicio_label->tipo_servicio = SERV_LABELER;
                servicio_label->nombre_archivo = NULL;
                servicio_label->tamano = tamano;
                servicio_label->direccion_fisicas = direccion_fisica;

                encolar_servicio(servicio_label);
            }
            case SYSCALL_REPORT:{
                int tamano = *(int*)list_get(args, 0);
                int direccion_fisica = *(int*)list_get(args, 1);

                t_servicio* servicio_report;
                servicio_report->tipo_servicio = SERV_REPORT;
                servicio_report->nombre_archivo = NULL;
                servicio_report->tamano = tamano;
                servicio_report->direccion_fisicas = direccion_fisica;

                encolar_servicio(servicio_report);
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
    uint32_t motivo = *(uint32_t*)list_get(args, 0);
    uint32_t jid = *(uint32_t*)list_get(args, 1);
    t_registros* registros = (t_registros*)list_get(args, 2);
    bool termino = false;

    pthread_mutex_lock(&mutex_estados);
    t_job* job = core->job_actual;
    if(job == NULL || job->jid != jid){
        pthread_mutex_unlock(&mutex_estados);
        log_error(loggerPLAN, "Devolucion inconsistente del JOB: %u", jid);
        return;
    }

    job->registros = *registros;

    if(motivo == MOTIVO_EXIT_JOB){
        log_info(loggerPLAN, "## (%u) - Solicito SYSCALL: EXIT", jid);
        job->cant_syscalls++;
        cambiar_estado_lock(job, JOB_EXIT);
        termino = true;
    }
    else if(motivo == MOTIVO_FIN_QUANTUM){
        log_info(loggerPLAN, "## (%u) - Desalojado por FIN DE QUANTUM", jid);
        cambiar_estado_lock(job, JOB_READY);
    } else{
        pthread_mutex_unlock(&mutex_estados);
        log_error(loggerPLAN, "## (%u) - Motivo de devolucion desconocido", jid);
        return;
    }

    marcar_core_libre(core);
    pthread_mutex_unlock(&mutex_estados);

    if(termino){
        loguear_fin_job(job, "EXIT");
       // placa_solicitar(PLAN_PLACA_FINALIZAR_JOB, jid, NULL);
        sem_post(&sem_multiprogramacion);
    }
    else{
        sem_post(&sem_ready);
    }
}

static void procesar_init_job(t_core* core, t_list* args){
    uint32_t jid = *(uint32_t*)list_get(args, 0);
    char* path = (char*)list_get(args, 1);

    log_info(loggerPLAN, "## (%u) - Solicito syscall: INIT_JOB", jid);

    pthread_mutex_lock(&mutex_estados);
    if(core->job_actual != NULL){
        core->job_actual->cant_syscalls++;
    }
    pthread_mutex_unlock(&mutex_estados);

    crear_job(path);
    enviar_op(core->socket, RESPUESTA_OK); // ES LO QUE NECESITA EL CORE PARA CONTINUAR SU EJECUCION.
}

static void desconectar_core(t_core* core){
    bool volver_a_ready = false;

    pthread_mutex_lock(&mutex_estados);
    list_remove_element(lista_cores, core);
    if(!core->ocupado){
        sem_trywait(&sem_cores_libres); // estaba liberando un core libre cuando en readlidad estaba ocupado
    }else if(core->job_actual != NULL){
        cambiar_estado_lock(core->job_actual, JOB_READY); // llevamos el job a ready
        volver_a_ready = true;
    }
    pthread_mutex_unlock(&mutex_estados);

    if(volver_a_ready) sem_post(&sem_ready);
    if(core->socket_interrupt != -1) close(core->socket_interrupt);
    log_info(loggerPLAN, "## Core desconectado : %d", core->identificador);
    // podriamos hacer un free(core), pero si llega a haber algun timer de quantum con su puntero podria generar algun fallo
    // hay q resolver ese memory leak mas adelante
}