#ifndef CONFIG_PLACA_H_
#define CONFIG_PLACA_H_
 
#include <commons/config.h>
#include <commons/log.h>
#include <stdlib.h>
#include <string.h>
 
typedef struct {
    char* puerto_escucha;
    char* log_level;
    int   tam_memoria;
    int   tam_pagina;
    int   retardo_memoria;
    char* algoritmo_reemplazo;
    char* path_instrucciones;
    char* path_offload;
    int   tam_offload;
    int   retardo_offload;
} t_config_placa;
 
extern t_config_placa* configPLACA;
extern t_log* loggerPLACA;
 
void iniciar_config(char* path_config);
void liberar_config(void);
 
#endif /* CONFIG_PLACA_H_ */