#include "main.h"
<<<<<<< HEAD
 
void* atender_cliente(void* arg);
=======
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
>>>>>>> 555d2d29af4e9d1eb5bc0c2ba3aee28f8095fa3d
 
int main(int argc, char* argv[]) {
    if (argc < 3) {
        printf("Uso: %s <config> <path_job_inicial>\n", argv[0]);
        return 1;
    }
 
    // 1. Config y logger
    iniciar_config(argv[1]);
    log_info(loggerPLAN, "## Planificador iniciando...");
    log_info(loggerPLAN, "## Job inicial: %s", argv[2]);
<<<<<<< HEAD
    char* path = argv[2];
=======
>>>>>>> 555d2d29af4e9d1eb5bc0c2ba3aee28f8095fa3d
 
    // 2. Conectarse a la Placa
    int socketPlaca = crearConexionCliente(configPLAN->ip_placa, configPLAN->puerto_placa);
    t_paquete* hsPlaca = crear_paquete(HANDSHAKE_PLANIFICADOR);
    enviar_paquete(hsPlaca, socketPlaca);
    eliminar_paquete(hsPlaca);
 
    int respPlaca = recibir_operacion(socketPlaca);
<<<<<<< HEAD
    t_list*valores = recibir_paquete(socketPlaca);
    free(valores);
    if (respPlaca == HANDSHAKE_OK) {
        log_info(loggerPLAN, "## Módulo: Placa");
        enviar_crear_job(socketPlaca,1,path);
        

=======
    if (respPlaca == HANDSHAKE_OK) {
        log_info(loggerPLAN, "## Módulo: Placa");
>>>>>>> 555d2d29af4e9d1eb5bc0c2ba3aee28f8095fa3d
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
<<<<<<< HEAD
    valores = recibir_paquete(socketStorage);
    free(valores);
=======
>>>>>>> 555d2d29af4e9d1eb5bc0c2ba3aee28f8095fa3d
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
<<<<<<< HEAD

static int32_t test_pedir_alloc(int socket_placa, uint32_t jid, uint32_t tamanio) {
    t_paquete* p = crear_paquete(PLAN_PLACA_ASIGNAR_ESPACIO);
    agregar_a_paquete(p, &jid, sizeof(uint32_t));
    agregar_a_paquete(p, &tamanio, sizeof(uint32_t));
    enviar_paquete(p, socket_placa);
    eliminar_paquete(p);

    op_code resp = recibir_operacion(socket_placa);
    t_list* valores = recibir_paquete(socket_placa);   // siempre se consume
    
    int32_t dir = *(uint32_t*) list_get(valores, 0);
    free(valores);
    return dir;
}

static bool test_pedir_carga(int socket_placa, uint32_t jid, uint32_t pagina) {
    t_paquete* p = crear_paquete(PLAN_PLACA_CARGAR_PAGINA);
    agregar_a_paquete(p, &jid, sizeof(uint32_t));
    agregar_a_paquete(p, &pagina, sizeof(uint32_t));
    enviar_paquete(p, socket_placa);
    eliminar_paquete(p);

    op_code resp = recibir_operacion(socket_placa);
    t_list* valores = recibir_paquete(socket_placa);
    free(valores);
    return resp == PLACA_PLAN_RESPUESTA_DATOS;
}




void enviar_crear_job(int socket_placa, int jid, char* path_pseudocodigo) {
    t_paquete* paquete = crear_paquete(PLAN_PLACA_CREAR_JOB); // ajustá el nombre real de tu op_code

    agregar_a_paquete(paquete, &jid, sizeof(uint32_t));
    agregar_a_paquete(paquete, path_pseudocodigo, strlen(path_pseudocodigo) + 1); // +1 por el \0

    enviar_paquete(paquete, socket_placa);
    eliminar_paquete(paquete);

    // ---- TEST TEMPORAL: borrar cuando termines de probar ----
    int32_t dir = test_pedir_alloc(socket_placa, jid, 128);
    
    printf("TEST alloc -> dir logica %d (esperado 0)\n", dir);

    bool ok = test_pedir_carga(socket_placa, jid, 0);
    printf("TEST carga pagina 0 -> %s\n", ok ? "OK" : "FALLO");
}

void* atender_cliente(void* arg) {
    int socket_cliente = *((int*)arg);
    free(arg);
 
    op_code cod = recibir_operacion(socket_cliente);
    t_paquete* resp;
 
    switch (cod) {
        case HANDSHAKE_CORE:
            t_list* valores = recibir_paquete(socket_cliente);
            free(valores);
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
=======
 */

static int conectar_y_handshake(char* ip, char* puerto, char* nombre_modulo){
    int sock = crearConexionCliente(ip, puerto);
    enviar_op(sock, HANDSHAKE_PLANIFICADOR);

    int respuesta = recibir_operacion(sock);
    if(respuesta != -1){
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

    socket_placa = conectar_y_handshake(configPLAN->ip_placa, configPLAN->puerto_placa, "Placa");
    if(socket_placa == -1){
        log_error(loggerPLAN, "Error al conectarse al Placa");
        return 1;
    }
    socket_storage = conectar_y_handshake(configPLAN->ip_storage, configPLAN->puerto_storage, "Storage");
    if (socket_storage == -1) {
        log_error(loggerPLAN, "Error al conectarse al Storage");
        return 1;
    }

    crear_job(argv[2]);

    pthread_t hilo_largo, hilo_corto;
    pthread_create(&hilo_largo, NULL, hilo_largo_plazo, NULL);
    pthread_create(&hilo_corto, NULL, hilo_planificador_corto_plazo, NULL);
    pthread_detach(hilo_largo);
    pthread_detach(hilo_corto);

    int socketServidor = crearConexionServidor(configPLAN->puerto_escucha);
    log_info(loggerPLAN, "## Servidor escuchando en puerto: %s", configPLAN->puerto_escucha);
    
    while(1){
        int cliente = esperarCliente(socketServidor);
        int* clientePtr = malloc(sizeof(clientePtr));
        *clientePtr = cliente;

        pthread_t hilo;
        pthread_create(&hilo, NULL, atender_cliente, clientePtr);
        pthread_detach(hilo);
    }

}
    
>>>>>>> 555d2d29af4e9d1eb5bc0c2ba3aee28f8095fa3d
