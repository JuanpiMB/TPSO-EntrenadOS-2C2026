#include "placa_handler.h"


static void atender_placa(t_placa* placa){
    while(1){
        int op = recibir_operacion(placa->socket);
        if(op == -1){
            desconectar_placa(placa);
            return;
        }
        t_list* args = recibir_paquete(placa->socket);

        switch(op) {
            default: {
                log_warning(loggerPLAN, "Operacion recibida del Placa desconocida: %d", op);
                break;
            }
        }
        list_destroy_and_destroy_elements(args, free);
    }
}

static void desconectar_placa(t_placa* placa);

void* atender_cliente(void* arg){
    int sock = *((int*)arg);
    free(arg);

    int op = recibir_operacion(sock);
    if(op == -1) return NULL;
    t_list* args = recibir_paquete(sock);

    switch(op){
        case HANDSHAKE_OK:{
            int id = *(int*)list_get(args, 0);

            t_placa* placa = malloc(sizeof(t_placa));
            placa->socket = sock;

            log_info(loggerPLAN, "Modulo: Placa");
            atender_placa(placa);
            free(placa);
            break;
        }
        case PLAN_PLACA_CARGAR_PAGINA:{
            int job_id = *(int*)list_get(args, 0);
            int nro_pagina = *(int*)list_get(args, 1);

            t_job* job = buscar_job_por_id(job_id);
            pthread_mutex_lock(&mutex_estados);
            cambiar_estado_locked(job, READY);
            pthread_mutex_unlock(&mutex_estados);

            free(job);
            break;
        }
        default:{
            log_warning(loggerPLAN, "Conexion Desconocida desde Placa - op %d", op);
            list_destroy_and_destroy_elements(args, free);
            enviar_op(sock, HANDSHAKE_ERROR);
            close(sock);
            break;
        }
    }

    list_destroy_and_destroy_elements(args, free);
    return NULL;
}