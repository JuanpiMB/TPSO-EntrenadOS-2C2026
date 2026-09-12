#include "configPlanificador.h"
 
t_config_planificador* configPLAN;
t_log* loggerPLAN;
 
void iniciar_config(char* path_config) {
    configPLAN = malloc(sizeof(t_config_planificador));
    t_config* config = config_create(path_config);
 
    configPLAN->puerto_escucha  = strdup(config_get_string_value(config, "PUERTO_ESCUCHA"));
    configPLAN->ip_placa  = strdup(config_get_string_value(config, "IP_PLACA"));
    configPLAN->puerto_placa  = strdup(config_get_string_value(config, "PUERTO_PLACA"));
    configPLAN->ip_storage  = strdup(config_get_string_value(config, "IP_STORAGE"));
    configPLAN->puerto_storage  = strdup(config_get_string_value(config, "PUERTO_STORAGE"));
    configPLAN->log_level  = strdup(config_get_string_value(config, "LOG_LEVEL"));
    configPLAN->algoritmo_planificacion = strdup(config_get_string_value(config, "ALGORITMO_PLANIFICACION"));
    configPLAN->rr_quantum   = config_get_int_value(config, "RR_QUANTUM");
    configPLAN->estimacion_inicial = config_get_int_value(config, "ESTIMACION_INICIAL");
    configPLAN->hrrn_alfa = (float)config_get_double_value(config, "HRRN_ALFA");
    configPLAN->grado_multiprogramacion = config_get_int_value(config, "GRADO_MULTIPROGRAMACION");
    configPLAN->path_datos = strdup(config_get_string_value(config, "PATH_DATOS"));
    configPLAN->retardo_loader = config_get_int_value(config, "RETARDO_LOADER");
    configPLAN->path_reportes  = strdup(config_get_string_value(config, "PATH_REPORTES"));
 
    config_destroy(config);
 
    loggerPLAN = log_create("planificador.log", "planificador", 1, log_level_from_string(configPLAN->log_level));
}
 
void liberar_config(void) {
    free(configPLAN->puerto_escucha);
    free(configPLAN->ip_placa);
    free(configPLAN->puerto_placa);
    free(configPLAN->ip_storage);
    free(configPLAN->puerto_storage);
    free(configPLAN->log_level);
    free(configPLAN->algoritmo_planificacion);
    free(configPLAN->path_datos);
    free(configPLAN->path_reportes);
    free(configPLAN);
    log_destroy(loggerPLAN);
}