#include "configPlaca.h"
 
t_config_placa* configPLACA;
t_log* loggerPLACA;
 
void iniciar_config(char* path_config) {
    configPLACA = malloc(sizeof(t_config_placa));
    t_config* config = config_create(path_config);
 
    configPLACA->puerto_escucha  = strdup(config_get_string_value(config, "PUERTO_ESCUCHA"));
    configPLACA->log_level  = strdup(config_get_string_value(config, "LOG_LEVEL"));
    configPLACA->tam_memoria  = config_get_int_value(config, "TAM_MEMORIA");
    configPLACA->tam_pagina  = config_get_int_value(config, "TAM_PAGINA");
    configPLACA->retardo_memoria  = config_get_int_value(config, "RETARDO_MEMORIA");
    configPLACA->algoritmo_reemplazo = strdup(config_get_string_value(config, "ALGORITMO_REEMPLAZO"));
    configPLACA->path_instrucciones  = strdup(config_get_string_value(config, "PATH_INSTRUCCIONES"));
    configPLACA->path_offload  = strdup(config_get_string_value(config, "PATH_OFFLOAD"));
    configPLACA->tam_offload   = config_get_int_value(config, "TAM_OFFLOAD");
    configPLACA->retardo_offload  = config_get_int_value(config, "RETARDO_OFFLOAD");
 
    config_destroy(config);
 
    loggerPLACA = log_create("placa.log", "placa", 1, log_level_from_string(configPLACA->log_level));
}
 
void liberar_config(void) {
    free(configPLACA->puerto_escucha);
    free(configPLACA->log_level);
    free(configPLACA->algoritmo_reemplazo);
    free(configPLACA->path_instrucciones);
    free(configPLACA->path_offload);
    free(configPLACA);
    log_destroy(loggerPLACA);
}