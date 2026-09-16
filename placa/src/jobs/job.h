#ifndef JOB_H_
#define JOB_H_

#include <stdbool.h>
#include <commons/collections/list.h>
#include <pthread.h>

typedef struct {
    int  numero_pagina;
    int  numero_marco;
    bool presente;
    bool uso;
    bool modificado;
    bool lockeada;
    long ultimo_uso;   //actualizado en cada acceso
} t_entrada_pagina;

typedef struct {
    int jid;
    int cantidad_paginas;
    t_entrada_pagina* tabla_paginas;
    char* path_pseudocodigo;
    pthread_mutex_t mutex_tabla;
} t_job;

void crear_job(int jid, char* path_pseudocodigo);
t_job* buscar_job(int jid);
void finalizar_job(int jid);

void cargar_pagina(int jid, int nro_pagina);

#endif