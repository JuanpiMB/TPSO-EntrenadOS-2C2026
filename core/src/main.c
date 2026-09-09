#include "main.h"
 
int main(int argc, char* argv[]) {
    if (argc < 3) {
        printf("Uso: %s <config> <identificador>\n", argv[0]);
        return 1;
    }
 
    // 1. Config y logger
    iniciar_config(argv[1], argv[2]);
    log_info(loggerCORE, "## Core %s iniciando...", argv[2]);
 
    // 2. Conectarse a la Placa
    int socketPlaca = crearConexionCliente(configCORE->ip_placa, configCORE->puerto_placa);
    t_paquete* hsPlaca = crear_paquete(HANDSHAKE_CORE);
    enviar_paquete(hsPlaca, socketPlaca);
    eliminar_paquete(hsPlaca);
 
    int respPlaca = recibir_operacion(socketPlaca);
    if (respPlaca == HANDSHAKE_OK) {
        log_info(loggerCORE, "## Conectado a Placa exitosamente");
    } else {
        log_error(loggerCORE, "Error al conectarse a la Placa");
        return 1;
    }
 
    // 3. Conectarse al Planificador
    int socketPlan = crearConexionCliente(configCORE->ip_planificador,
                                          configCORE->puerto_planificador);
    t_paquete* hsPlan = crear_paquete(HANDSHAKE_CORE);
    enviar_paquete(hsPlan, socketPlan);
    eliminar_paquete(hsPlan);
 
    int respPlan = recibir_operacion(socketPlan);
    if (respPlan == HANDSHAKE_OK) {
        log_info(loggerCORE, "## Conectado a Planificador exitosamente");
    } else {
        log_error(loggerCORE, "Error al conectarse al Planificador");
        return 1;
    }
 
    // Por ahora queda esperando la lógica posta la hacemos en el checkpoint 2
    log_info(loggerCORE, "## Core %s listo y esperando trabajo", argv[2]);
    pause();
 
    liberar_config();
    return 0;
}