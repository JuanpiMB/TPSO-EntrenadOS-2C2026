#include "main.h"
 
void* atender_cliente(void* arg);
 
int main(int argc, char* argv[]) {
    if (argc < 2) {
        printf("Uso: %s <config>\n", argv[0]);
        return 1;
    }
 
    // 1. Config y logger
    iniciar_config(argv[1]);
    log_info(loggerSTOR, "## Storage iniciando...");
 
    // 2. Levantar servidor (atiende solo al Planificador)
    int socketServidor = crearConexionServidor(configSTOR->puerto_escucha);
    log_info(loggerSTOR, "## Servidor escuchando en puerto %s", configSTOR->puerto_escucha);
 
    // 3. Aceptar conexiones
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
        case HANDSHAKE_PLANIFICADOR:
            resp = crear_paquete(HANDSHAKE_OK);
            enviar_paquete(resp, socket_cliente);
            eliminar_paquete(resp);
            log_info(loggerSTOR, "## Módulo: Planificador");
            break;
 
        default:
            log_warning(loggerSTOR, "Conexión desconocida - op: %d", cod);
            resp = crear_paquete(HANDSHAKE_ERROR);
            enviar_paquete(resp, socket_cliente);
            eliminar_paquete(resp);
            break;
    }
 
    return NULL;
}