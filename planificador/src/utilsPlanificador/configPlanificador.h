#ifndef CONFIG_PLANIFICADOR_H_
#define CONFIG_PLANIFICADOR_H_
 
#include <commons/config.h>
#include <commons/log.h>
#include <stdlib.h>
#include <string.h>
 
typedef struct {
    // Campos del enunciado
    char* puerto_escucha;
    char* ip_placa;
    char* puerto_placa;
    char* ip_storage;
    char* puerto_storage;
    char* log_level;
    char* algoritmo_planificacion;
    int   rr_quantum;
    int   estimacion_inicial;
    float hrrn_alfa;
    int   grado_multiprogramacion;
    char* path_datos;
    int   retardo_loader;
    char* path_reportes;
} t_config_planificador;
 
extern t_config_planificador* configPLAN;
extern t_log* loggerPLAN;
 
void iniciar_config(char* path_config);
void liberar_config(void);
 
#endif /* CONFIG_PLANIFICADOR_H_ */