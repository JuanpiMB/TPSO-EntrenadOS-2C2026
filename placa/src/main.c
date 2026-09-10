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
    liberar_config();
    return 0;
}
 
void* atender_cliente(void* arg) {
    int socket_cliente = *((int*)arg);
    free(arg);
    


    op_code cod = recibir_operacion(socket_cliente);
    t_paquete* resp;
 
    switch (cod) {
        case HANDSHAKE_PLANIFICADOR:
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
 
        default:
            log_warning(loggerPLACA, "Conexión desconocida - op: %d", cod);
            resp = crear_paquete(HANDSHAKE_ERROR);
            enviar_paquete(resp, socket_cliente);
            eliminar_paquete(resp);
            break;
    }
     
    return NULL;
}