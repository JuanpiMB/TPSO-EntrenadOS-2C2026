#include "main.h"
 
static bool esperar_handshake_ok(int sock) {
    if (recibir_operacion(sock) != HANDSHAKE_OK) return false;
    list_destroy_and_destroy_elements(recibir_paquete(sock), free);
    return true;
}

int main(int argc, char* argv[]) {
    if (argc < 3) {
        printf("Uso: %s <config> <identificador>\n", argv[0]);
        return 1;
    }
    


    // 1. Config y logger
    iniciar_config(argv[1], argv[2]);
    log_info(loggerCORE, "## Core %s iniciando...", argv[2]);
    int identificador = atoi(argv[2]);

   
    // 2. Conectarse a la Placa
    int socketPlaca = crearConexionCliente(configCORE->ip_placa, configCORE->puerto_placa);
    t_paquete* hsPlaca = crear_paquete(HANDSHAKE_CORE);
    enviar_paquete(hsPlaca, socketPlaca);
    eliminar_paquete(hsPlaca);
 
    if (esperar_handshake_ok(socketPlaca))
        log_info(loggerCORE, "## Conectado a Placa exitosamente");
    else {
        log_error(loggerCORE, "Error al conectarse a la Placa");        
        return 1;
    }
 
    // 3. Conectarse al Planificador
    int socketPlan = crearConexionCliente(configCORE->ip_planificador, configCORE->puerto_planificador);
    t_paquete* hsPlan = crear_paquete(HANDSHAKE_CORE);
    agregar_a_paquete(hsPlan, &identificador, sizeof(int));
    enviar_paquete(hsPlan, socketPlan);
    eliminar_paquete(hsPlan);
 
    if (esperar_handshake_ok(socketPlan))
        log_info(loggerCORE, "## Conectado a Planificador exitosamente");        
    else {
        log_error(loggerCORE, "Error al conectarse al Planificador");        
        return 1;
    }


    int socketInt = crearConexionCliente(configCORE->ip_planificador, configCORE->puerto_planificador);
    t_paquete* hsInt = crear_paquete(HANDSHAKE_CORE_INTERRUPT);
    agregar_a_paquete(hsInt, &identificador, sizeof(int));
    enviar_paquete(hsInt, socketInt);
    eliminar_paquete(hsInt);

    if (!esperar_handshake_ok(socketInt)) {
        log_error(loggerCORE, "Error en handshake de interrupciones");
        return 1;
    }
 
    // 4. loop principal espera jobs y los ejecuta
    iniciar_ejecucion(socketPlan, socketPlaca, socketInt, loggerCORE);
 
    liberar_config();
    return 0;
}