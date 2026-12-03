#include "main.h"
#include "consola.h"
void* atender_cliente(void* arg) {
    int socket_cliente = *((int*)arg);
    free(arg);
    bool conectado = true;

    while (conectado) {
        int cod = recibir_operacion(socket_cliente);

        if (cod == -1) {
            // El cliente se desconectó
            log_info(loggerSTOR, "Cliente desconectado del socket %d", socket_cliente);
            break;
        }
        switch (cod) {
            case HANDSHAKE_PLANIFICADOR: {
                t_list* valores = recibir_paquete(socket_cliente);                
                list_destroy_and_destroy_elements(valores, free);
                t_paquete* resp = crear_paquete(HANDSHAKE_OK);
                enviar_paquete(resp, socket_cliente);
                eliminar_paquete(resp);
                log_info(loggerSTOR, "## Módulo: Planificador");
                break;
            }
            case PLAN_STOR_GUARDAR_CHECKPOINT: {
                log_info(loggerSTOR, "Solicitud para Guardar Checkpoint recibida");
                t_list* valores = recibir_paquete(socket_cliente);
                char* nombre = (char*)list_get(valores, 0);
                uint32_t tamanio = *((uint32_t*)list_get(valores, 1));
                void* datos = list_get(valores, 2);

                t_resp_operacion resultado = guardar_checkpoint(nombre, datos, tamanio);

                t_paquete* resp;
                if (resultado == OP_EXITO) {
                    resp = crear_paquete(STOR_PLAN_RESPUESTA_OK);
                } else {
                    resp = crear_paquete(STOR_PLAN_SIN_ESPACIO);
                }
                enviar_paquete(resp, socket_cliente);
                eliminar_paquete(resp);
                
                list_destroy_and_destroy_elements(valores, free);
                break;
            }
            case PLAN_STOR_CARGAR_CHECKPOINT: {
                log_info(loggerSTOR, "Solicitud para Cargar Checkpoint recibida");
                t_list* valores = recibir_paquete(socket_cliente);
                char* nombre = (char*)list_get(valores, 0);
                void* datos = NULL;
                uint32_t tamanio = 0;

                t_resp_operacion resultado = cargar_checkpoint(nombre, &datos, &tamanio);

                t_paquete* resp;
                if (resultado == OP_EXITO) {
                    resp = crear_paquete(STOR_PLAN_RESPUESTA_DATOS);
                    agregar_a_paquete(resp, &tamanio, sizeof(uint32_t));
                    agregar_a_paquete(resp, datos, tamanio);
                    free(datos); 
                } else {
                    resp = crear_paquete(STOR_PLAN_NO_EXISTE);
                }
                enviar_paquete(resp, socket_cliente);
                eliminar_paquete(resp);

                list_destroy_and_destroy_elements(valores, free);
                break;
            }
            case PLAN_STOR_ELIMINAR_CHECKPOINT: {
                log_info(loggerSTOR, "Solicitud para Eliminar Checkpoint recibida");
                t_list* valores = recibir_paquete(socket_cliente);
                char* nombre = (char*)list_get(valores, 0);

                t_resp_operacion resultado = eliminar_checkpoint(nombre);

                t_paquete* resp;
                if (resultado == OP_EXITO) {
                    resp = crear_paquete(STOR_PLAN_RESPUESTA_OK);
                } else {
                    resp = crear_paquete(STOR_PLAN_NO_EXISTE);
                }
                enviar_paquete(resp, socket_cliente);
                eliminar_paquete(resp);
                    
                list_destroy_and_destroy_elements(valores, free);
                break;
            }
            case -1:
                log_info(loggerSTOR, "Planificador desconectado");
                conectado = false;
                break;
            default:
                log_warning(loggerSTOR, "Código de operación desconocido recibido: %d", cod);                
                break;
        }
    }
    liberar_conexion(socket_cliente);
    return NULL;
}
int main(int argc, char* argv[]) {
    if (argc < 2) {
        printf("Uso: %s <config>\n", argv[0]);
        return 1;
    }
    // 1. Iniciar configuración y logger
    iniciar_config(argv[1]);
    log_info(loggerSTOR, "## Storage iniciando...");

    // 2. Montar / Formatear el Filesystem
    iniciar_filesystem();
    pthread_t hilo_consola;
    int error_consola = pthread_create(&hilo_consola, NULL, hilo_consola_storage, NULL);
    if (error_consola != 0) {
        log_error(loggerSTOR, "No se pudo iniciar la consola local: %d", error_consola);
        destruir_filesystem();
        liberar_config();
        return 1;
    }
    pthread_detach(hilo_consola);
    // 3. Levantar servidor (atiende al Planificador)
    int socketServidor = crearConexionServidor(configSTOR->puerto_escucha);
    log_info(loggerSTOR, "## Servidor escuchando en puerto %s", configSTOR->puerto_escucha);

    // 5. Iniciar hilo de la Consola local interactiva 
    pthread_t hilo_consola;
    pthread_create(&hilo_consola, NULL, iniciar_consola, NULL);
    pthread_detach(hilo_consola);

    // 6. Bucle para aceptar conexiones de clientes
    while (1) {
        int cliente = esperarCliente(socketServidor);
        int* clientePtr = malloc(sizeof(int));
        *clientePtr = cliente;
        pthread_t hilo;
        pthread_create(&hilo, NULL, atender_cliente, clientePtr);
        pthread_detach(hilo);
    }
    // Limpieza final de recursos
    destruir_filesystem();
    liberar_config();
    return 0;
}