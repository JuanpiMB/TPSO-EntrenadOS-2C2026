#include "configStorage.h"
 
t_config_storage* configSTOR;
t_log* loggerSTOR;
 
void iniciar_config(char* path_config) {
    configSTOR = malloc(sizeof(t_config_storage));
    t_config* config = config_create(path_config);
 
    configSTOR->puerto_escucha  = strdup(config_get_string_value(config, "PUERTO_ESCUCHA"));
    configSTOR->log_level = strdup(config_get_string_value(config, "LOG_LEVEL"));
    configSTOR->path_storage  = strdup(config_get_string_value(config, "PATH_STORAGE"));
    configSTOR->cant_bloques   = config_get_int_value(config, "CANT_BLOQUES");
    configSTOR->tam_bloque  = config_get_int_value(config, "TAM_BLOQUE");
    configSTOR->bloques_directorio  = config_get_int_value(config, "BLOQUES_DIRECTORIO");
    configSTOR->retardo_acceso_bloque = config_get_int_value(config, "RETARDO_ACCESO_BLOQUE");
    configSTOR->retardo_commit  = config_get_int_value(config, "RETARDO_COMMIT");
 
    config_destroy(config);
 
    loggerSTOR = log_create("storage.log", "storage", 1, log_level_from_string(configSTOR->log_level));
}
 
void liberar_config(void) {
    free(configSTOR->puerto_escucha);
    free(configSTOR->log_level);
    free(configSTOR->path_storage);
    free(configSTOR);
    log_destroy(loggerSTOR);
}