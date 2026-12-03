#include "configCore.h"
#include <commons/string.h>
#include <stdbool.h>
 
t_config_core* configCORE;
t_log* loggerCORE;
 
void iniciar_config(char* path_config, char* id) {
    configCORE = malloc(sizeof(t_config_core));
    t_config* config = config_create(path_config);
 
    configCORE->log_level = strdup(config_get_string_value(config, "LOG_LEVEL"));
    configCORE->ip_planificador = strdup(config_get_string_value(config, "IP_PLANIFICADOR"));
    configCORE->puerto_planificador = strdup(config_get_string_value(config, "PUERTO_PLANIFICADOR"));
    configCORE->ip_placa  = strdup(config_get_string_value(config, "IP_PLACA"));
    configCORE->puerto_placa  = strdup(config_get_string_value(config, "PUERTO_PLACA"));
    bool tiene_tam_pagina = config_has_property(config, "TAM_PAGINA");
    configCORE->tam_pagina = tiene_tam_pagina ? config_get_int_value(config, "TAM_PAGINA") : 64;
 
    config_destroy(config);
 
    char* log_file = string_from_format("core_%s.log", id);
    char* log_name = string_from_format("core-%s", id);
    loggerCORE = log_create(log_file, log_name, 1, log_level_from_string(configCORE->log_level));
    free(log_file);
    free(log_name);
    if (!tiene_tam_pagina) {
        log_warning(loggerCORE, "TAM_PAGINA no configurado; se asumen 64 bytes");
    }
}
 
void liberar_config(void) {
    free(configCORE->log_level);
    free(configCORE->ip_planificador);
    free(configCORE->puerto_planificador);
    free(configCORE->ip_placa);
    free(configCORE->puerto_placa);
    free(configCORE);
    log_destroy(loggerCORE);
}