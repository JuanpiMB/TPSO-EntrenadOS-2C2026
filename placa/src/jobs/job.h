#ifndef JOB_H_
#define JOB_H_

#include <stdint.h>
#include <stdbool.h>
#include <pthread.h>
#include <commons/collections/list.h>
#include <commons/string.h>


// Estructuras
typedef struct {
    uint32_t numero_pagina;
    int32_t  numero_marco;
    bool     presente;
    bool     uso;
    bool     modificado;
    bool     asignada;
    bool     lockeada;
    uint64_t ultimo_uso;     //LRU
} t_entrada_pagina;

typedef struct {
    uint32_t jid;
    uint32_t cantidad_paginas;
    t_entrada_pagina* tabla_paginas;
    char* path_pseudocodigo;
    pthread_mutex_t mutex_tabla;
    t_list* instrucciones;
    t_list* asignaciones; 
} t_job;

typedef struct {
    uint32_t pag_inicio;
    uint32_t cant_paginas;
    uint32_t tamanio;
}t_asignacion;

// Gestión de Jobs
void inicializar_jobs(void);
int32_t crear_job(uint32_t jid, const char* path_pseudocodigo);
t_job* buscar_job(uint32_t jid);
t_job* buscar_job_sin_lock(uint32_t jid);
void finalizar_job(uint32_t jid);
void destruir_jobs();

//instrucciones
char* obtener_instruccion(uint32_t jid, uint32_t pc);
static t_list* cargar_instrucciones(const char* nombre_archivo);

// Paginación
int32_t asignar_espacio(uint32_t jid, uint32_t tamanio);
bool liberar_espacio(uint32_t jid, uint32_t direccion_logica);
int32_t obtener_marco(uint32_t jid, uint32_t numero_pagina);
int32_t cargar_pagina(uint32_t jid, uint32_t nro_pagina);
void deslockear_paginas(uint32_t jid);

uint64_t proximo_acceso(void);
int32_t ejecutar_reemplazo(void);
static bool elegir_victima_lru(t_job** job_v, uint32_t* pag_v);
static bool elegir_victima_clock(t_job** job_v, uint32_t* pag_v);



uint32_t cantidad_marcos_lockeados(void);
uint32_t cantidad_jobs(void);
void listar_jobs(void);

#endif 