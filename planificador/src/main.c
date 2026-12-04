#include "main.h"
#include "planificador.h"
#include "utilsPlanificador/job.h"
#include "core_handler.h"
 
/*void* atender_cliente(void* arg){
    int socket_cliente = *((int*)arg);
    free(arg);
 
    op_code cod = recibir_operacion(socket_cliente);
    t_paquete* resp;
 
    switch (cod) {
        case HANDSHAKE_CORE:
            resp = crear_paquete(HANDSHAKE_OK);
            enviar_paquete(resp, socket_cliente);
            eliminar_paquete(resp);
            log_info(loggerPLAN, "## Módulo: Core");
            break;
 
        default:
            log_warning(loggerPLAN, "Conexión desconocida - op: %d", cod);
            resp = crear_paquete(HANDSHAKE_ERROR);
            enviar_paquete(resp, socket_cliente);
            eliminar_paquete(resp);
            break;
    }
 
    return NULL;
}

 
int main(int argc, char* argv[]) {
    if (argc < 3) {
        printf("Uso: %s <config> <path_job_inicial>\n", argv[0]);
        return 1;
    }
 
    // 1. Config y logger
    iniciar_config(argv[1]);
    log_info(loggerPLAN, "## Planificador iniciando...");
    log_info(loggerPLAN, "## Job inicial: %s", argv[2]);
    char* path = argv[2];
 
    // 2. Conectarse a la Placa
    int socketPlaca = crearConexionCliente(configPLAN->ip_placa, configPLAN->puerto_placa);
    t_paquete* hsPlaca = crear_paquete(HANDSHAKE_PLANIFICADOR);
    enviar_paquete(hsPlaca, socketPlaca);
    eliminar_paquete(hsPlaca);
 
    int respPlaca = recibir_operacion(socketPlaca);
    t_list*valores = recibir_paquete(socketPlaca);
    free(valores);
    if (respPlaca == HANDSHAKE_OK) {
        log_info(loggerPLAN, "## Módulo: Placa");
        enviar_crear_job(socketPlaca,1,path);
        

    } else {
        log_error(loggerPLAN, "Error al conectarse a la Placa");
        return 1;
    }
 
    // 3. Conectarse al Storage
    int socketStorage = crearConexionCliente(configPLAN->ip_storage, configPLAN->puerto_storage);
    t_paquete* hsStorage = crear_paquete(HANDSHAKE_PLANIFICADOR);
    enviar_paquete(hsStorage, socketStorage);
    eliminar_paquete(hsStorage);
 
    int respStorage = recibir_operacion(socketStorage);
    valores = recibir_paquete(socketStorage);
    free(valores);
    if (respStorage == HANDSHAKE_OK) {
        log_info(loggerPLAN, "## Módulo: Storage");
    } else {
        log_error(loggerPLAN, "Error al conectarse al Storage");
        return 1;
    }
 
    // 4. Levantar servidor para Cores
    int socketServidor = crearConexionServidor(configPLAN->puerto_escucha);
    log_info(loggerPLAN, "## Servidor escuchando en puerto %s", configPLAN->puerto_escucha);
 
    // 5. Aceptar conexiones (loop infinito, un hilo por Core)
    while (1) {
        int cliente = esperarCliente(socketServidor);
        int* clientePtr = malloc(sizeof(int));
        *clientePtr = cliente;
 
        pthread_t hilo;
        pthread_create(&hilo, NULL, atender_cliente, clientePtr);
        pthread_detach(hilo);
    }
 
    liberar_config();
    return 0;
}
 */

static int conectar_y_handshake(char* ip, char* puerto, char* nombre_modulo){
    int sock = crearConexionCliente(ip, puerto);
    enviar_op(sock, HANDSHAKE_PLANIFICADOR);

    int respuesta = recibir_operacion(sock);
    if(respuesta == -1){
        return -1;
    }
    list_destroy_and_destroy_elements(recibir_paquete(sock), free);

    if(respuesta != HANDSHAKE_OK){
        close(sock);
        return -1;
    }
    log_info(loggerPLAN, "## Modulo: %s", nombre_modulo);
    return sock;
}

int main(int argc, char* argv[]){
    if(argc < 3){
        printf("Uso: %s <config> <path_job_inicial>\n", argv[0]);
        return 1;
    }

    iniciar_config(argv[1]);
    iniciar_planificador();
    log_info(loggerPLAN, "## Planificador iniciando...");

    placa->socket = conectar_y_handshake(configPLAN->ip_placa, configPLAN->puerto_placa, "Placa");
    if(placa->socket == -1){
        log_error(loggerPLAN, "Error al conectarse al Placa");
        return 1;
    }
    storage->socket = conectar_y_handshake(configPLAN->ip_storage, configPLAN->puerto_storage, "Storage");
    if (storage->socket == -1) {
        log_error(loggerPLAN, "Error al conectarse al Storage");
        return 1;
    }

    int socketServidor = crearConexionServidor(configPLAN->puerto_escucha);
    log_info(loggerPLAN, "## Servidor escuchando en puerto: %s", configPLAN->puerto_escucha);

    
    
    pthread_t hilo_largo, hilo_corto;
    pthread_create(&hilo_largo, NULL, hilo_largo_plazo, NULL);
    pthread_create(&hilo_corto, NULL, hilo_planificador_corto_plazo, NULL);
    pthread_detach(hilo_largo);
    pthread_detach(hilo_corto);


    // Necesaria la creacion e inicializacion de estos hilos para el funcionamiento de los servicios de planificador
    pthread_t hilo_ldr, hilo_lbl, hilo_log, hilo_str;
    pthread_create(&hilo_ldr, NULL, hilo_loader, NULL);
    pthread_create(&hilo_lbl, NULL, hilo_labeler, NULL);
    pthread_create(&hilo_log, NULL, hilo_logger, NULL);
    pthread_create(&hilo_str, NULL, hilo_storage, NULL);
    pthread_detach(hilo_ldr);
    pthread_detach(hilo_lbl);
    pthread_detach(hilo_log);
    pthread_detach(hilo_str);

    printf("argc=%d, path=%s\n", argc, argv[2]);
    fflush(stdout);
    t_job* job = crear_job(argv[2]);
    
    if (job == NULL){
        log_error(loggerPLAN, "Error al crear el job");
        return -1;
    }
    
    while(1){
        int cliente = esperarCliente(socketServidor);
        if (cliente == -1) {
            log_error(loggerPLAN, "Error al aceptar cliente");
            continue;
        }

        int* clientePtr = malloc(sizeof(clientePtr));
        *clientePtr = cliente;

        pthread_t hilo;
        pthread_create(&hilo, NULL, atender_cliente, clientePtr);
        pthread_detach(hilo);
    }

}
    
