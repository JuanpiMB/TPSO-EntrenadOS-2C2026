#ifndef CONFIG_STORAGE_H_
#define CONFIG_STORAGE_H_

#include <utilsStorage/sharedStorage.h>
#include <commons/config.h>
#include <commons/log.h>

typedef struct {
    char* puerto_escucha;
    char* log_level;
    char* path_storage;
    int   cant_bloques;
    int   tam_bloque;
    int   bloques_directorio;
    int   retardo_acceso_bloque;
    int   retardo_commit;
} t_config_storage;
 
extern t_config_storage* configSTOR;
extern t_log* loggerSTOR;
 
void iniciar_config(char* path_config);
void liberar_config(void);
 
#endif /* CONFIG_STORAGE_H_ */