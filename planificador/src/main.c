#include "main.h"
 
void* atender_cliente(void* arg);
 
int main(int argc, char* argv[]) {
    if (argc < 3) {
        printf("Uso: %s <config> <path_job_inicial>\n", argv[0]);
        return 1;
    }
 
    // 1. Config y logger
    iniciar_config(argv[1]);
    log_info(loggerPLAN, "## Planificador iniciando...");
    log_info(loggerPLAN, "## Job inicial: %s", argv[2]);
 
    // 2. Conectarse a la Placa
    int socketPlaca = crearConexionCliente(configPLAN->ip_placa, configPLAN->puerto_placa);
    t_paquete* hsPlaca = crear_paquete(HANDSHAKE_PLANIFICADOR);
    enviar_paquete(hsPlaca, socketPlaca);
    eliminar_paquete(hsPlaca);
 
    int respPlaca = recibir_operacion(socketPlaca);
    if (respPlaca == HANDSHAKE_OK) {
        log_info(loggerPLAN, "## Módulo: Placa");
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
 
void* atender_cliente(void* arg) {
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