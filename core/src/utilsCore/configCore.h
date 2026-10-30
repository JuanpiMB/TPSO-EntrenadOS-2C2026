#ifndef CONFIG_CORE_H_
#define CONFIG_CORE_H_
 
#include <commons/config.h>
#include <commons/log.h>
#include <stdlib.h>
#include <string.h>
 
typedef struct {
    char* log_level;
    char* ip_planificador;
    char* puerto_planificador;
    char* ip_placa;
    char* puerto_placa;
int tam_pagina; 
} t_config_core;
 
extern t_config_core* configCORE;
extern t_log* loggerCORE;
 
void iniciar_config(char* path_config, char* id);
void liberar_config(void);
 
#endif /* CONFIG_CORE_H_ */