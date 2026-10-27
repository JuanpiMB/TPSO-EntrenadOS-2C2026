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
        t_list* valores = NULL;
        t_paquete* resp = NULL;
        uint32_t jid = 0;
 
        switch (cod) {
            case HANDSHAKE_PLANIFICADOR:
                valores = recibir_paquete(socket_cliente);
                free(valores); 
                
                resp = crear_paquete(HANDSHAKE_OK);
                enviar_paquete(resp, socket_cliente);
                eliminar_paquete(resp);
                log_info(loggerPLACA, "## Módulo: Planificador");
                break;
    
            case HANDSHAKE_CORE:
                valores = recibir_paquete(socket_cliente);
                free(valores);
                resp = crear_paquete(HANDSHAKE_OK);
                enviar_paquete(resp, socket_cliente);
                eliminar_paquete(resp);
                log_info(loggerPLACA, "## Módulo: Core");
                break;

            case PLAN_PLACA_CREAR_JOB:
                valores = recibir_paquete(socket_cliente);
                
                jid = *(uint32_t*) list_get(valores, 0);
                char* path = (char*) list_get(valores, 1);
                
                uint32_t jidref = crear_job(jid,path);

                if(jidref!=-1){
                    log_info(loggerPLACA, "## JID: %d - Job Creado",jidref);
                }
                else{
                    log_warning(loggerPLACA, "No se pudo crar job %d", jid);
                }
                free(valores);              
                break;
            
            case PLAN_PLACA_ASIGNAR_ESPACIO:
                
                valores = recibir_paquete(socket_cliente);
                
                jid = *(uint32_t*) list_get(valores, 0);
                uint32_t tamanio = *(uint32_t*) list_get(valores, 1);
                
                free(valores);
                int32_t dir_logica = asignar_espacio(jid, tamanio);

                
                if (dir_logica >= 0) {
                    resp = crear_paquete(PLACA_PLAN_RESPUESTA_DATOS);
                    agregar_a_paquete(resp, &dir_logica, sizeof(int32_t));
                    log_info(loggerPLACA, "## JID: %u - Asignación - Dirección Lógica: %u - Tamaño: %u", jid, dir_logica, tamanio);
                } else {
                    resp = crear_paquete(PLACA_PLAN_SIN_ESPACIO);  //SE SUPONE QUE FALLA SOLO SI NO HAY ESPACIO EN OFLOAD
                }
                enviar_paquete(resp, socket_cliente);
                
                eliminar_paquete(resp);
                break;
            
            case PLAN_PLACA_CARGAR_PAGINA:
                valores = recibir_paquete(socket_cliente);
                uint32_t jid = *(uint32_t*) list_get(valores, 0);
                uint32_t pagina = *(uint32_t*) list_get(valores, 1);
                free(valores);                  
                uint32_t marco = cargar_pagina(jid, pagina);

                if(marco != -1){
                    log_info(loggerPLACA, "## JID: %u - Subida a Memoria - Página: %u - Marco: %d", jid, pagina, marco);
                    resp = crear_paquete(PLACA_PLAN_RESPUESTA_DATOS);
                    agregar_a_paquete(resp, &marco, sizeof(int32_t));
                }
                else{
                    resp = crear_paquete(PLACA_PLAN_SIN_ESPACIO);  //FALLA SI NO HAY ESPACIO O SI EL JOB NO EXISTE
                }
                enviar_paquete(resp, socket_cliente);
                eliminar_paquete(resp);

                break;

            case CORE_PLACA_OBTENER_MARCO: 
                jid    = *(uint32_t*) list_get(valores, 0);
                pagina = *(uint32_t*) list_get(valores, 1);

                marco = obtener_marco(jid, pagina);

                
                if (marco >= 0) {
                    resp = crear_paquete(PLACA_CORE_MARCO);
                    agregar_a_paquete(resp, &marco, sizeof(int32_t));
                } else {
                    resp= crear_paquete(PLACA_CORE_PAGE_FAULT);
                }
                enviar_paquete(resp, socket_cliente);
                eliminar_paquete(resp);
                break;
            


            case PLAN_PLACA_DESLOCK_PAGINAS:                
                jid = *(uint32_t*) list_get(valores, 0);
                deslockear_paginas(jid);
                resp = crear_paquete(PLACA_PLAN_RESPUESTA_OK);
                enviar_paquete(resp, socket_cliente);
                eliminar_paquete(resp);
                break;

            case PLAN_PLACA_LEER: {
                t_list* valores = recibir_paquete(socket_cliente);
                uint32_t jid = *(uint32_t*) list_get(valores, 0);
                uint32_t dir = *(uint32_t*) list_get(valores, 1);
                uint32_t tam = *(uint32_t*) list_get(valores, 2);
                list_destroy_and_destroy_elements(valores, free);

                void* buffer = malloc(tam);
                bool ok = leer_datos(jid, dir, tam, buffer);

                t_paquete* r;
                if (ok) {
                    r = crear_paquete(PLACA_PLAN_RESPUESTA_DATOS);
                    agregar_a_paquete(r, buffer, tam);       // bytes crudos, sin +1: no es un string
                } else {
                    r = crear_paquete(PLACA_PLAN_RESPUESTA_DATOS);
                }
                enviar_paquete(r, socket_cliente);
                eliminar_paquete(r);
                free(buffer);
                break;
            }

            case PLAN_PLACA_ESCRIBIR: {
                t_list* valores = recibir_paquete(socket_cliente);
                uint32_t jid = *(uint32_t*) list_get(valores, 0);
                uint32_t dir = *(uint32_t*) list_get(valores, 1);
                uint32_t tam = *(uint32_t*) list_get(valores, 2);
                void* contenido = list_get(valores, 3);

                bool ok = escribir_datos(jid, dir, tam, contenido);
                list_destroy_and_destroy_elements(valores, free);   // recién después de escribir

                t_paquete* r = crear_paquete(ok ? PLACA_PLAN_RESPUESTA_OK : PLACA_PLAN_SIN_ESPACIO);
                enviar_paquete(r, socket_cliente);
                eliminar_paquete(r);
                break;
            }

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