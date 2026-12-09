#include "main.h"
#include "planificador.h"
#include "utilsPlanificador/job.h"
#include "core_handler.h"
#include <signal.h>
#include <unistd.h>

static volatile sig_atomic_t finalizar = 0;
static int socketServidor = -1;

static void manejar_senal(int sig) {
    (void)sig;
    finalizar = 1;
    if (socketServidor != -1) {
        close(socketServidor);
        socketServidor = -1;
    }
}
 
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

    fflush(stdout);
    t_job* job = crear_job(argv[2]);
    
    if (job == NULL){
        log_error(loggerPLAN, "Error al crear el job");
        return -1;
    }
    
    while(!finalizar){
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

    pthread_cancel(hilo_largo);
    pthread_cancel(hilo_corto);
    pthread_cancel(hilo_ldr);
    pthread_cancel(hilo_lbl);
    pthread_cancel(hilo_log);
    pthread_cancel(hilo_str);

    pthread_join(hilo_largo, NULL);
    pthread_join(hilo_corto, NULL);
    pthread_join(hilo_ldr, NULL);
    pthread_join(hilo_lbl, NULL);
    pthread_join(hilo_log, NULL);
    pthread_join(hilo_str, NULL);

    destruir_planificador();
    liberar_config();

    return 0;
}
    
