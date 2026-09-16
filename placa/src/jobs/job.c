#include "job.h"
#include <stdlib.h>
#include <pthread.h>

#include "memoria/memoria.h"
#include "ofload/ofload.h"
#include "utilsPlaca/configPlaca.h"

static t_list* jobs;                    // lista de t_job*, PRIVADA a este .c
static pthread_mutex_t mutex_jobs = PTHREAD_MUTEX_INITIALIZER;


t_entrada_pagina* crear_tabla_paginas(int cantidad_paginas) {
    t_entrada_pagina* tabla = malloc(sizeof(t_entrada_pagina) * cantidad_paginas);
    for (int i = 0; i < cantidad_paginas; i++) {
        tabla[i].numero_pagina = i;
        tabla[i].numero_marco  = -1;      // sin marco asignado todavía
        tabla[i].presente      = false;
        tabla[i].uso           = false;
        tabla[i].modificado    = false;
        tabla[i].lockeada      = false;
        tabla[i].ultimo_uso      = 0;
    }
    return tabla;
}


void inicializar_jobs(void) {
    jobs = list_create();
}

void crear_job(int jid, char* path_pseudocodigo) {
    t_job* job = malloc(sizeof(t_job));
    job->jid = jid;
    job->path_pseudocodigo = strdup(path_pseudocodigo);
    job->cantidad_paginas = 0;
    job->tabla_paginas = NULL;   // se crea recién en la Asignación de espacio

    pthread_mutex_lock(&mutex_jobs);
    list_add(jobs, job);
    pthread_mutex_unlock(&mutex_jobs);
}

t_job* buscar_job(int jid) {
    pthread_mutex_lock(&mutex_jobs);
    t_job* encontrado = NULL;
    for (int i = 0; i < list_size(jobs); i++) {
        t_job* job = list_get(jobs, i);
        if (job->jid == jid) {
            encontrado = job;
            break;
        }
    }
    pthread_mutex_unlock(&mutex_jobs);
    return encontrado;
}


// REVISAR!!!! FALTA LIBERAR OFLOAD !!!!!!!!!
void finalizar_job(int jid) {
    t_job* job = buscar_job(jid);
    pthread_mutex_destroy(&job->mutex_tabla);
    free(job->tabla_paginas);
    free(job->path_pseudocodigo);
    free(job);
}


int asignar_espacio(int jid, int tamanio) {
    t_job* job = buscar_job(jid);
    if (job == NULL) return -1;

    int cant_paginas_nuevas = (int) ceil((double) tamanio / tam_pagina);

    pthread_mutex_lock(&job->mutex_tabla);

    // 1. Verificar espacio en el Offload
    if (!offload_tiene_espacio(cant_paginas_nuevas)) {
        pthread_mutex_unlock(&job->mutex_tabla);
        return -1;   // avisa al planificador
    }

    int pagina_inicio = job->cantidad_paginas;

    // 2. Agrandar la tabla de páginas
    job->tabla_paginas = realloc(job->tabla_paginas,
        sizeof(t_entrada_pagina) * (job->cantidad_paginas + cant_paginas_nuevas));

    for (int i = 0; i < cant_paginas_nuevas; i++) {
        int idx = pagina_inicio + i;
        job->tabla_paginas[idx].numero_pagina = idx;
        job->tabla_paginas[idx].numero_marco  = -1;
        job->tabla_paginas[idx].presente      = false;
        job->tabla_paginas[idx].uso           = false;
        job->tabla_paginas[idx].modificado    = false;
        job->tabla_paginas[idx].lockeada      = false;
        job->tabla_paginas[idx].ultimo_uso    = 0;

        // 3. Reservar el espacio de esta página en el Offload
        offload_reservar_pagina(jid, idx);
    }

    job->cantidad_paginas += cant_paginas_nuevas;

    pthread_mutex_unlock(&job->mutex_tabla);

    int direccion_logica_inicio = pagina_inicio * tam_pagina;


    return direccion_logica_inicio;
}


bool liberar_espacio(int jid, int direccion_logica) {
    t_job* job = buscar_job(jid);
    if (job == NULL) return false;

    int pagina_inicio = direccion_logica / tam_pagina;

    pthread_mutex_lock(&job->mutex_tabla);

    
    int i = 0;

    // POR LO QUE ENTENDI DEL ENUNCIADO, LIBERAR_ESPACIO() TIENE QUE LIBERAR TODO EL ESPACIO DEL JOB
    // NO ENTENDI PORQUE PASA LA DIRECCION LOGICA POR PARAMETRO

    while (&job->tabla_paginas[i]){  // !!!REVISAR VALIDACION!!!      LA IDEA ES QUE RECORRA HASTA QUE LLEGUE A LA ULTIMA PAGINA DE LA TABLA DE PAGINAS
        t_entrada_pagina* entrada = &job->tabla_paginas[i];
        if (entrada->presente) {
            liberar_marco(entrada->numero_marco);
            entrada->presente = false;
            entrada->numero_marco = -1;
        }
        offload_liberar_pagina(jid, i);

        i+=1;
    }

    pthread_mutex_unlock(&job->mutex_tabla);
    return true;
}



int obtener_marco(int jid, int numero_pagina){
    t_job* job = buscar_job(jid);

    t_entrada_pagina* pagina = &job->tabla_paginas[numero_pagina];
    if(pagina->presente && pagina->numero_marco > -1){
        return pagina->numero_marco;
    }
    return -1;  // !!!!!!!!!!PAGE FAULT!!!!!!!!!!

    
}



void cargar_pagina(int jid, int nro_pagina) {
    t_job* job = buscar_job(jid);
    if (job == NULL) return; // manejar error, ver abajo

    // 1. Conseguir marco (o hacer reemplazo si no hay libres)
    int marco = obtener_marco_libre();
    if (marco == -1) {
        marco = ejecutar_reemplazo();   // elige víctima, la baja a Offload si hace falta, devuelve el marco
    }

    // 2. Traer el contenido desde el Offload
    void* contenido = malloc(tam_pagina);
    offload_leer_pagina(jid, nro_pagina, contenido);  // adentro aplica RETARDO_OFFLOAD

    // 3. Copiarlo a memoria física
    escribir_memoria(contenido, marco * tam_pagina, tam_pagina);
    free(contenido);

    // 4. Actualizar la tabla de páginas de ESTE Job
    pthread_mutex_lock(&job->mutex_tabla);
    t_entrada_pagina* entrada = &job->tabla_paginas[nro_pagina];
    entrada->numero_marco = marco;
    entrada->presente     = true;
    entrada->uso          = true;
    entrada->modificado   = false;   // recién llegada, todavía no la escribieron
    entrada->ultimo_uso   = proximo_acceso();
    pthread_mutex_unlock(&job->mutex_tabla);

    log_info(loggerPLACA, "## JID: %d - Subida a Memoria - Página: %d - Marco: %d",
             jid, nro_pagina, marco);

    //usleep(retardo_memoria * 1000);   // antes de responder al Planificador
}


int proximo_acceso(){
    return -1;
}