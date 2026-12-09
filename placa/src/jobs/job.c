#include "job.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <pthread.h>

#include "memoria/memoria.h"
#include "ofload/ofload.h"
#include "utilsPlaca/configPlaca.h"

static t_list* jobs = NULL;
static uint32_t puntero_clock = 0;
static pthread_mutex_t mutex_jobs = PTHREAD_MUTEX_INITIALIZER;
static uint64_t contador_accesos = 0;
static pthread_mutex_t mutex_contador = PTHREAD_MUTEX_INITIALIZER;


void inicializar_jobs(void) {
    pthread_mutex_lock(&mutex_jobs);
    if (jobs == NULL) {
        jobs = list_create();
    }
    pthread_mutex_unlock(&mutex_jobs);
}

static void destruir_job_elemento(void* elem){
    t_job* job = (t_job*) elem;
    if(job == NULL) return;

    list_destroy_and_destroy_elements(job->asignaciones, free);

    pthread_mutex_lock(&job->mutex_tabla);
    for(uint32_t i = 0 ; i < job->cantidad_paginas ; i++){
        t_entrada_pagina* entrada = &job->tabla_paginas[i];
        if(entrada->presente && entrada->numero_marco >= 0){
            liberar_marco((uint32_t) entrada->numero_marco);
        }

        offload_liberar_pagina(job->jid, i);
    }

    pthread_mutex_unlock(&job->mutex_tabla);
    pthread_mutex_destroy(&job->mutex_tabla);

    free(job->tabla_paginas);
    free(job->path_pseudocodigo);
    list_destroy_and_destroy_elements(job->instrucciones, free);
    free(job);
}

void destruir_jobs(){
    pthread_mutex_lock(&mutex_jobs);
    if(jobs != NULL){
        list_destroy_and_destroy_elements(jobs, destruir_job_elemento);
        jobs = NULL;
    }

    pthread_mutex_unlock(&mutex_jobs);
    pthread_mutex_destroy(&mutex_jobs);
    pthread_mutex_destroy(&mutex_contador);

}

static t_list* cargar_instrucciones(const char* nombre_archivo) {
    char* base = configPLACA->path_instrucciones;
    char* ruta = NULL;

    if(nombre_archivo[0] == '/'){
        ruta = strdup(nombre_archivo);
    }else{
        ruta = string_from_format("%s%s%s", base,
                                  string_ends_with(base, "/") ? "" : "/", nombre_archivo);
    }

    FILE* f = fopen(ruta, "r");

    if (f == NULL && nombre_archivo[0] == '/') {
        const char* subruta = strstr(nombre_archivo, "/scripts/");
        if (subruta != NULL) {
            subruta += strlen("/scripts/");
            free(ruta);
            ruta = string_from_format("%s%s%s", base,
                                      string_ends_with(base, "/") ? "" : "/", subruta);
            f = fopen(ruta, "r");
        }
    }

    if (f == NULL) {
        log_error(loggerPLACA, "No se pudo abrir el archivo de instrucciones: %s", ruta);
        free(ruta);
        return NULL;
    }
    free(ruta);

    t_list* lista = list_create();
    char* linea = NULL;
    size_t cap = 0;
    while (getline(&linea, &cap, f) != -1) {
        linea[strcspn(linea, "\r\n")] = '\0';
        if (linea[0] == '\0') continue;           
        list_add(lista, strdup(linea));
    }
    free(linea);
    fclose(f);
    return lista;
}






int32_t crear_job(uint32_t jid, const char* path_pseudocodigo) {    
    if(path_pseudocodigo == NULL){
        log_error(loggerPLACA, "## JID: %u - Path de pseudocodigo NULL", jid);
        return -1;
    }
    
    
    t_list* instrucciones = cargar_instrucciones(path_pseudocodigo);
    if (instrucciones == NULL){        
        log_error(loggerPLACA, "## JID: %u - No se pudo abrir pseudocódigo: %s", jid, path_pseudocodigo);
        return -1;
    }
    
    pthread_mutex_lock(&mutex_jobs);
    if (buscar_job_sin_lock(jid) != NULL) {          // JID repetido
        pthread_mutex_unlock(&mutex_jobs);
        log_error(loggerPLACA, "## JID: %u - JID duplicado", jid);
        list_destroy_and_destroy_elements(instrucciones, free);
        return -1;
    }

    t_job* job = malloc(sizeof(t_job));
    if (job == NULL) {
        pthread_mutex_unlock(&mutex_jobs);
        list_destroy_and_destroy_elements(instrucciones, free);
        return -1;
    }

    job->jid = jid;
    job->path_pseudocodigo = strdup(path_pseudocodigo);
    job->cantidad_paginas = 0;
    job->tabla_paginas = NULL;
    job->instrucciones = instrucciones;
    job->asignaciones = list_create();
    pthread_mutex_init(&job->mutex_tabla, NULL);

    list_add(jobs, job);
    pthread_mutex_unlock(&mutex_jobs);
    return jid;
}


char* obtener_instruccion(uint32_t jid, uint32_t pc) {
    pthread_mutex_lock(&mutex_jobs);
    t_job* job = buscar_job_sin_lock(jid);
    if (job == NULL || pc >= (uint32_t) list_size(job->instrucciones)){
        pthread_mutex_unlock(&mutex_jobs);
        return NULL;
    }
    char* instr = strdup(list_get(job->instrucciones, pc));
    pthread_mutex_unlock(&mutex_jobs);
    return instr;   // no se modifica
}

t_job* buscar_job(uint32_t jid) {
    pthread_mutex_lock(&mutex_jobs);
    t_job* encontrado = buscar_job_sin_lock(jid);
    pthread_mutex_unlock(&mutex_jobs);
    return encontrado;
}

t_job* buscar_job_sin_lock(uint32_t jid) {
    for (int i = 0; i < list_size(jobs); i++) {
        t_job* job = list_get(jobs, i);
        if (job->jid == jid) return job;
    }
    return NULL;
}

void finalizar_job(uint32_t jid) {
    pthread_mutex_lock(&mutex_jobs);
    
    t_job* job = NULL;
    int index_a_eliminar = -1;

    for (int i = 0; i < list_size(jobs); i++) {
        t_job* actual = list_get(jobs, i);
        if (actual->jid == jid) {
            job = actual;
            index_a_eliminar = i;
            break;
        }
    }

    if (job == NULL) {
        pthread_mutex_unlock(&mutex_jobs);
        return;
    }
    
    list_destroy_and_destroy_elements(job->asignaciones, free);
    list_remove(jobs, index_a_eliminar);
    
    pthread_mutex_unlock(&mutex_jobs);
    pthread_mutex_lock(&job->mutex_tabla);

    
    for (uint32_t i = 0; i < job->cantidad_paginas; i++) {
        t_entrada_pagina* entrada = &job->tabla_paginas[i];
        if (entrada->presente && entrada->numero_marco >= 0) {
            liberar_marco((uint32_t)entrada->numero_marco);
        }
        offload_liberar_pagina(jid, i);
    }

    pthread_mutex_unlock(&job->mutex_tabla);
    pthread_mutex_destroy(&job->mutex_tabla);

    free(job->tabla_paginas);
    free(job->path_pseudocodigo);
    list_destroy_and_destroy_elements(job->instrucciones, free);
    free(job);
}

int32_t asignar_espacio(uint32_t jid, uint32_t tamanio) {
    
    t_job* job = buscar_job(jid);
    if (job == NULL){
        log_error(loggerPLACA, "## JID: %u Job inexistente", jid);
        return -1;
    } 


    uint32_t cant_paginas_nuevas = (tamanio + configPLACA->tam_pagina - 1) / configPLACA->tam_pagina;

    pthread_mutex_lock(&job->mutex_tabla);

    uint32_t pagina_inicio = job->cantidad_paginas;
    uint32_t total_paginas = pagina_inicio + cant_paginas_nuevas;

    if (!(offload_reservar_paginas(jid, pagina_inicio, cant_paginas_nuevas))) {        
        pthread_mutex_unlock(&job->mutex_tabla);
        log_warning(loggerPLACA, "## JID: %u - Sin espacio en Offload para %u bytes, necesarias %u paginas", jid, tamanio, cant_paginas_nuevas);
        return -1;
    }
    
    t_entrada_pagina* nueva_tabla = realloc(job->tabla_paginas, sizeof(t_entrada_pagina) * total_paginas);
    if (nueva_tabla == NULL) {
        for (uint32_t i = 0; i < cant_paginas_nuevas; i++) {
            offload_liberar_pagina(jid, pagina_inicio + i);
        }
        pthread_mutex_unlock(&job->mutex_tabla);
        log_error(loggerPLACA, "## JID: %u - Sin espacio para la tabla de paginas, al solicitar reservar un total de %u paginas", jid, total_paginas);
        return -1;
    }
    job->tabla_paginas = nueva_tabla;

    for (uint32_t i = 0; i < cant_paginas_nuevas; i++) {
        uint32_t idx = pagina_inicio + i;
        job->tabla_paginas[idx].numero_pagina = idx;
        job->tabla_paginas[idx].numero_marco  = -1;
        job->tabla_paginas[idx].presente      = false;
        job->tabla_paginas[idx].uso           = false;
        job->tabla_paginas[idx].modificado    = false;
        job->tabla_paginas[idx].lockeada      = false;
        job->tabla_paginas[idx].asignada      = true;
        job->tabla_paginas[idx].ultimo_uso    = 0;
    }
    job->cantidad_paginas = total_paginas;

    t_asignacion* a = malloc(sizeof(t_asignacion));
    a->pag_inicio   = pagina_inicio;
    a->cant_paginas = cant_paginas_nuevas;
    a->tamanio      = tamanio;
    list_add(job->asignaciones, a);

    pthread_mutex_unlock(&job->mutex_tabla);

    return (int32_t)(pagina_inicio * configPLACA->tam_pagina);
}

bool liberar_espacio(uint32_t jid, uint32_t direccion_logica) {             
    t_job* job = buscar_job(jid);
    if (job == NULL){
        log_warning(loggerPLACA, "FREE: el JID %u no existe (dir lógica %u)", jid, direccion_logica);
        return false;
    }

    if (direccion_logica % configPLACA->tam_pagina != 0) {
        log_warning(loggerPLACA, "FREE: JID %u - dirección lógica %u no está alineada al inicio de página", jid, direccion_logica);
        return false;
    }

    uint32_t pag_ini = direccion_logica / configPLACA->tam_pagina;

    pthread_mutex_lock(&job->mutex_tabla);
    t_asignacion* a = NULL;
    //uint32_t tamanio = job->cantidad_paginas * configPLACA->tam_pagina;

    for (uint32_t i = 0; i < list_size(job->asignaciones); i++) {
        t_asignacion* x = list_get(job->asignaciones, i);
        if (x->pag_inicio == pag_ini) { a = x; break; }
    }

    if (!a) { 
        log_warning(loggerPLACA,"FREE: JID %u - no hay asignación que empiece en la página %u (dir lógica %u). Asignaciones existentes: %d",jid, pag_ini, direccion_logica, list_size(job->asignaciones));
        pthread_mutex_unlock(&job->mutex_tabla); return false; 
    }

    for (uint32_t i = a->pag_inicio; i < a->pag_inicio + a->cant_paginas; i++) {
        t_entrada_pagina* e = &job->tabla_paginas[i];
        if (e->presente) liberar_marco(e->numero_marco);
        e->presente = false; e->numero_marco = -1;
        e->lockeada = false; e->asignada = false;
        offload_liberar_pagina(jid, i);
    }
    uint32_t tam = a->tamanio;
    list_remove_element(job->asignaciones, a);
    free(a);

    pthread_mutex_unlock(&job->mutex_tabla);

    log_info(loggerPLACA, "## JID: %u - Liberación - Dirección Lógica: %u - Tamaño: %u", jid, direccion_logica, tam);

    return true;
}

int32_t obtener_marco(uint32_t jid, uint32_t numero_pagina) {
    t_job* job = buscar_job(jid);
    if (job == NULL) return -1;

    pthread_mutex_lock(&job->mutex_tabla);

    if (numero_pagina >= job->cantidad_paginas || !job->tabla_paginas[numero_pagina].asignada) {
        pthread_mutex_unlock(&job->mutex_tabla);
        return -1;
    }

    t_entrada_pagina* pagina = &job->tabla_paginas[numero_pagina];
    int32_t marco = -1;

    if (pagina->presente && pagina->numero_marco >= 0) {
        marco = pagina->numero_marco;
        pagina->lockeada  = true;               
        pagina->uso       = true;               
        pagina->ultimo_uso = proximo_acceso();  
    }

    pthread_mutex_unlock(&job->mutex_tabla);
    return marco;  // -1 Page Fault
}

int32_t cargar_pagina(uint32_t jid, uint32_t nro_pagina) {
    t_job* job = buscar_job(jid);
    if (job == NULL) return -1;

    pthread_mutex_lock(&job->mutex_tabla);
    if(nro_pagina >= job->cantidad_paginas || !job->tabla_paginas[nro_pagina].asignada){
        pthread_mutex_unlock(&job->mutex_tabla);
        return -1;
    }

    if(job->tabla_paginas[nro_pagina].presente && job->tabla_paginas[nro_pagina].numero_marco >= 0){
        int32_t marco_existente = job->tabla_paginas[nro_pagina].numero_marco;
        pthread_mutex_unlock(&job->mutex_tabla);
        return marco_existente;
    }
    pthread_mutex_unlock(&job->mutex_tabla);

    // 1. Conseguir marco o reemplazar
    int32_t marco = obtener_marco_libre();
    if (marco == -1) {
        marco = ejecutar_reemplazo();
        if (marco == -1) return -1;
    }

    // 2. Traer contenido desde Offload
    void* contenido = malloc(configPLACA->tam_pagina);
    offload_leer_pagina(jid, nro_pagina, contenido);

    
    escribir_memoria(contenido, (uint32_t)marco * configPLACA->tam_pagina, configPLACA->tam_pagina);
    free(contenido);

    pthread_mutex_lock(&job->mutex_tabla);
    if (nro_pagina < job->cantidad_paginas && job->tabla_paginas[nro_pagina].asignada) {
        t_entrada_pagina* entrada = &job->tabla_paginas[nro_pagina];
        entrada->numero_marco = marco;
        entrada->presente     = true;
        entrada->uso          = true;
        entrada->modificado   = false;
        entrada->ultimo_uso   = proximo_acceso();
    }
    else{
        pthread_mutex_unlock(&job->mutex_tabla);
        liberar_marco(marco);
        return -1;
    }
    pthread_mutex_unlock(&job->mutex_tabla);
    
    return marco;
}

uint64_t proximo_acceso() {
    pthread_mutex_lock(&mutex_contador);
    uint64_t v = ++contador_accesos;
    pthread_mutex_unlock(&mutex_contador);
    return v;
}

void deslockear_paginas(uint32_t jid) {
    t_job* job = buscar_job(jid);
    if (job == NULL) return;

    pthread_mutex_lock(&job->mutex_tabla);
    for (uint32_t i = 0; i < job->cantidad_paginas; i++) {
        job->tabla_paginas[i].lockeada = false;
    }
    pthread_mutex_unlock(&job->mutex_tabla);

    //log_info(loggerPLACA, "## (%u) - Deslockeo de páginas", jid);
}


int32_t ejecutar_reemplazo(void) {
    bool usar_clock = (strcmp(configPLACA->algoritmo_reemplazo, "CLOCK-M") == 0);

    pthread_mutex_lock(&mutex_jobs);

    while (true) {
        t_job* job_v = NULL;
        uint32_t pag_v = 0;

        bool hay = usar_clock ? elegir_victima_clock(&job_v, &pag_v) : elegir_victima_lru(&job_v, &pag_v);

        if (!hay) {
            pthread_mutex_unlock(&mutex_jobs);
            return -1;
        }

        pthread_mutex_lock(&job_v->mutex_tabla);

        
        if (pag_v >= job_v->cantidad_paginas) { pthread_mutex_unlock(&job_v->mutex_tabla); continue; }
        t_entrada_pagina* e = &job_v->tabla_paginas[pag_v];
        if (!e->presente || e->lockeada)       { pthread_mutex_unlock(&job_v->mutex_tabla); continue; }

        uint32_t marco = (uint32_t) e->numero_marco;

        if (e->modificado) {
            void* contenido = malloc(configPLACA->tam_pagina);
            leer_memoria(contenido, marco * configPLACA->tam_pagina, configPLACA->tam_pagina);
            offload_escribir_pagina(job_v->jid, pag_v, contenido);
            free(contenido);
            log_info(loggerPLACA, "## JID: %u - Bajada al Offload - Página: %u", job_v->jid, pag_v);
        }

        log_info(loggerPLACA, "## Reemplazo - Marco: %u - JID Víctima: %u - Página Víctima: %u",
                 marco, job_v->jid, pag_v);

        e->presente     = false;
        e->numero_marco = -1;
        e->uso          = false;
        e->modificado   = false;

        pthread_mutex_unlock(&job_v->mutex_tabla);
        pthread_mutex_unlock(&mutex_jobs);
        return (int32_t) marco;
    }
}


static bool elegir_victima_lru(t_job** job_v, uint32_t* pag_v) {
    bool hay = false;
    uint64_t menor = 0;

    for (int j = 0; j < list_size(jobs); j++) {
        t_job* job = list_get(jobs, j);
        pthread_mutex_lock(&job->mutex_tabla);
        for (uint32_t i = 0; i < job->cantidad_paginas; i++) {
            t_entrada_pagina* e = &job->tabla_paginas[i];
            if (e->presente && !e->lockeada && (!hay || e->ultimo_uso < menor)) {
                hay = true;
                menor = e->ultimo_uso;
                *job_v = job;
                *pag_v = i;
            }
        }
        pthread_mutex_unlock(&job->mutex_tabla);
    }
    return hay;
}


static bool elegir_victima_clock(t_job** job_v, uint32_t* pag_v) {
    uint32_t n = configPLACA->tam_memoria / configPLACA->tam_pagina;
    t_duenio_marco* duenios = calloc(n, sizeof(t_duenio_marco));

    uint32_t candidatos = 0;
    for (int j = 0; j < list_size(jobs); j++) {
        t_job* job = list_get(jobs, j);
        pthread_mutex_lock(&job->mutex_tabla);
        for (uint32_t i = 0; i < job->cantidad_paginas; i++) {
            t_entrada_pagina* e = &job->tabla_paginas[i];
            if (e->presente && !e->lockeada && e->numero_marco >= 0) {
                duenios[e->numero_marco].job = job;
                duenios[e->numero_marco].pagina = i;
                candidatos++;
            }
        }
        pthread_mutex_unlock(&job->mutex_tabla);
    }

    if (candidatos == 0) {
        free(duenios);
        return false;
    }

    bool encontrada = false;
    for (int ronda = 0; ronda < 3 && !encontrada; ronda++) {

        
        for (uint32_t k = 0; k < n && !encontrada; k++) {
            uint32_t m = (puntero_clock + k) % n;
            t_job* job = duenios[m].job;
            if (job == NULL) continue;

            pthread_mutex_lock(&job->mutex_tabla);
            if (duenios[m].pagina < job->cantidad_paginas) {
                t_entrada_pagina* e = &job->tabla_paginas[duenios[m].pagina];
                if (!e->uso && !e->modificado) {
                    *job_v = job;
                    *pag_v = duenios[m].pagina;
                    puntero_clock = (m + 1) % n;
                    encontrada = true;
                }
            }
            pthread_mutex_unlock(&job->mutex_tabla);
        }
        if (encontrada) break;

        for (uint32_t k = 0; k < n && !encontrada; k++) {
            uint32_t m = (puntero_clock + k) % n;
            t_job* job = duenios[m].job;
            if (job == NULL) continue;

            pthread_mutex_lock(&job->mutex_tabla);
            if (duenios[m].pagina < job->cantidad_paginas) {
                t_entrada_pagina* e = &job->tabla_paginas[duenios[m].pagina];
                if (!e->uso && e->modificado) {
                    *job_v = job;
                    *pag_v = duenios[m].pagina;
                    puntero_clock = (m + 1) % n;
                    encontrada = true;
                } else {
                    e->uso = false;
                }
            }
            pthread_mutex_unlock(&job->mutex_tabla);
        }
    }

    free(duenios);
    return encontrada;
}


uint32_t cantidad_marcos_lockeados(void) {
    uint32_t n = 0;
    pthread_mutex_lock(&mutex_jobs);
    for (int j = 0; j < list_size(jobs); j++) {
        t_job* job = list_get(jobs, j);
        pthread_mutex_lock(&job->mutex_tabla);
        for (uint32_t i = 0; i < job->cantidad_paginas; i++)
            if (job->tabla_paginas[i].presente && job->tabla_paginas[i].lockeada) n++;
        pthread_mutex_unlock(&job->mutex_tabla);
    }
    pthread_mutex_unlock(&mutex_jobs);
    return n;
}

uint32_t cantidad_jobs(void) {
    pthread_mutex_lock(&mutex_jobs);
    uint32_t n = list_size(jobs);
    pthread_mutex_unlock(&mutex_jobs);
    return n;
}

void listar_jobs(void) {
    pthread_mutex_lock(&mutex_jobs);
    if (list_size(jobs) == 0){
        printf("No hay Jobs registrados.\n");
    } else {
        for (int j = 0; j < list_size(jobs); j++) {
            t_job* job = list_get(jobs, j);
            pthread_mutex_lock(&job->mutex_tabla);
            uint32_t res = 0, tot = 0;
            for (uint32_t i = 0; i < job->cantidad_paginas; i++) {
                if (job->tabla_paginas[i].presente) res++;
                if (job->tabla_paginas[i].asignada) tot++;
            }
            printf("JID: %u | Residentes: %u | Totales: %u\n", job->jid, res, tot);
            pthread_mutex_unlock(&job->mutex_tabla);
        }
    }
    pthread_mutex_unlock(&mutex_jobs);
}