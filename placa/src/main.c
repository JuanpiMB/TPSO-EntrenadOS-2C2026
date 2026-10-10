#include "main.h"
 
void* atender_cliente(void* arg);
 
int main(int argc, char* argv[]) {
    if (argc < 2) {
        printf("Uso: %s <config>\n", argv[0]);
        return 1;
    }
 
    // 1. Config y logger
    iniciar_config(argv[1]);
    log_info(loggerPLACA, "## Placa iniciando...");

 
    // 2. Levantar servidor (atiende Planificador y Cores)
    int socketServidor = crearConexionServidor(configPLACA->puerto_escucha);
    log_info(loggerPLACA, "## Servidor escuchando en puerto %s", configPLACA->puerto_escucha);


    // 3. Iniciar RAM
    
    inicializar_memoria(configPLACA->tam_memoria, configPLACA->tam_pagina);
    inicializar_offload(configPLACA->path_offload, configPLACA->tam_offload, configPLACA->tam_pagina, configPLACA->retardo_offload);
    inicializar_jobs();


    // 4. Aceptar conexiones
    while (1) {
        int cliente = esperarCliente(socketServidor);
        int* clientePtr = malloc(sizeof(int));
        *clientePtr = cliente;
 
        pthread_t hilo;
        pthread_create(&hilo, NULL, atender_cliente, clientePtr);
        pthread_detach(hilo);
    }
 
    destruir_memoria();
    destruir_offload();
    liberar_config();
    return 0;
}

void* atender_cliente(void* arg) {
    int socket_cliente = *((int*)arg);
    free(arg);
    

    while (1) {
            op_code cod = recibir_operacion(socket_cliente);
            if (cod == -1) {
                // El cliente se desconectó
                log_info(loggerPLACA, "Cliente desconectado del socket %d", socket_cliente);
                break;
            }

        t_paquete* resp = NULL;
 
        switch (cod) {
            case HANDSHAKE_PLANIFICADOR:
                t_list* vacio = recibir_paquete(socket_cliente);
                list_destroy_and_destroy_elements(vacio, free);
                
                resp = crear_paquete(HANDSHAKE_OK);
                enviar_paquete(resp, socket_cliente);
                eliminar_paquete(resp);
                log_info(loggerPLACA, "## Módulo: Planificador");
                break;
    
            case HANDSHAKE_CORE:
                resp = crear_paquete(HANDSHAKE_OK);
                enviar_paquete(resp, socket_cliente);
                eliminar_paquete(resp);
                log_info(loggerPLACA, "## Módulo: Core");
                break;

            case PLAN_PLACA_CREAR_JOB:
                t_list* valores = recibir_paquete(socket_cliente);
                
                uint32_t jid = *(uint32_t*) list_get(valores, 0);
                char* path = (char*) list_get(valores, 1);
                
                jid = crear_job(jid,path);

                log_info(loggerPLACA, "## JID: %d - Job Creado",jid);

                list_destroy_and_destroy_elements(valores, free);
                free(jid);
                free(path);
                break;
            
            case PLAN_PLACA_CARGAR_PAGINA:
                
                t_list* valoresCP = recibir_paquete(socket_cliente);
                uint32_t jidCP = *(uint32_t*) list_get(valoresCP, 0);
                uint32_t tamanio = *(uint32_t*) list_get(valoresCP, 1);
                list_destroy_and_destroy_elements(valores, free);
                
                int32_t dir_logica = asignar_espacio(jidCP, tamanio);

                t_paquete* resp;
                if (dir_logica >= 0) {
                    resp = crear_paquete(PLACA_PLAN_RESPUESTA_DATOS);
                    agregar_a_paquete(resp, &dir_logica, sizeof(int32_t));
                    log_info(loggerPLACA, "## JID: %d - Asignación - Dirección Lógica: %s - Tamaño: %d", jidCP, dir_logica, tamanio);
                } else {
                    resp = crear_paquete(PLACA_PLAN_SIN_ESPACIO);  //SE SUPONE QUE FALLA SOLO SI NO HAY ESPACIO EN OFLOAD
                }
                enviar_paquete(resp, socket_cliente);
                eliminar_paquete(resp);
                break;

            default:
                log_warning(loggerPLACA, "Conexión desconocida - op: %d", cod);
                resp = crear_paquete(HANDSHAKE_ERROR);
                enviar_paquete(resp, socket_cliente);
                eliminar_paquete(resp);
                break;
        }
    }
    
    close(socket_cliente);
    return NULL;
}