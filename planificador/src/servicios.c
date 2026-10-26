#include "servicios.h"
#include "utilsPlanificador/job.h"
#include "utilsPlanificador/structuresPlanificador.h"

void encolar_servicio(t_cola_servicio* cola_servicio, t_servicio* servicio){
    pthread_mutex_lock(&(cola_servicio->mutex_servicio));
    queue_push(cola_servicio->cola, servicio);
    pthread_mutex_unlock(&(cola_servicio->mutex_servicio));
    sem_post(&(cola_servicio->sem_servicio));
}

t_servicio* desencolar_servicio(t_cola_servicio* cola_servicio){
    sem_wait(&(cola_servicio->sem_servicio));
    pthread_mutex_lock(&(cola_servicio->mutex_servicio));
    t_servicio* servicio_retorno = queue_pop(cola_servicio->cola);
    pthread_mutex_unlock(&(cola_servicio->mutex_servicio));
    return servicio_retorno;
}

char* recibir_input_teclado(int tam_bytes){
    char* raw_input = string_new();
    string_append(&raw_input, readline(">"));
    int len_input = string_length(raw_input);

    char* input = malloc(tam_bytes);

    if(raw_input == NULL) log_warning(loggerPLAN, "El comando ingresado no contiene bytes");

    if(len_input >= tam_bytes){
        if (len_input > tam_bytes) log_warning(loggerPLAN, "El comando ingresado excede el tamaño máximo permitido de %d bytes. Se truncará el comando a %d bytes.", tam_bytes, tam_bytes);
    
        memcpy(input, raw_input, tam_bytes);
        log_info(loggerPLAN, "Comando truncado: %.*s", tam_bytes, input);
    } else {
        log_info(loggerPLAN, "Ingrese la cantidad de caracteres solicitada");
    }
    free(raw_input);
    return input;
}

void recorrer_tramo(t_tramo tramo){
    
}

void loader(void* archivo, int tamano, int direccion_fisica){

}

void labeler(int tamano, int direccion_fisica){
    char* input = recibir_input_teclado(tamano);
    escribir_memoria_job(input, direccion_fisica);
}

void report(int tamano, int direccion_fisica){

}


//-----------------------------FINALIZACION SERVICIO-----------------------------------

static void finalizar_servicio(t_servicio* servicio, const char* nombre_servicio){
    placa_solicitar(PLAN_PLACA_DESLOCK_PAGINAS, servicio->jid, NULL, -1);

    pthread_mutex_lock(&mutex_estados);
    t_job* job = buscar_job_por_id(servicio->jid); 
    if(job != NULL) {
        cambiar_estado_locked(job, JOB_READY);
        log_info(loggerPLAN, "## (%u) finalizó %s y pasa a READY", job->jid, nombre_servicio);
    } else {
        log_error(loggerPLAN, "No se encontró el Job %u al finalizar el servicio", servicio->jid);
    }
    pthread_mutex_unlock(&mutex_estados);

    if(job != NULL){
        sem_post(&sem_ready);
    }

    if(servicio->nombre_archivo != NULL){
        free(servicio->nombre_archivo);
    }
    list_destroy_and_destroy_elements(servicio->tramos, free);
    free(servicio);
}


//------------------------------- EJECUCION DE CADA SERVICIO -----------------------------------

void ejecutar_loader(t_servicio* servicio){
    char* path = string_from_format("%s/%s", configPLAN->path_datos, servicio->nombre_archivo);
    FILE* archivo = fopen(path, "rb"); //rb= read binary
    if(archivo == NULL){
        log_error(loggerPLAN, "No se pudo abrir el archivo de datos: %s", path);
        free(path);
        return;
    }

    //tenemos que hacer que haya un retardo, dado en la config del planificador:
    usleep(configPLAN->retardo_loader);

    for(int i = 0 ; i < list_size(servicio->tramos) ; i++){
        t_tramo* tramo = list_get(servicio->tramos, i);

        void* buffer = malloc(tramo->tamano); // necesitamos un buffer que sea el que guarde temporalmente los datos que vamos leyendo por cada tramo, luego se libera y se vuelve a hacer cn cada trmo
        fread(buffer, 1, tramo->tamano, archivo);

        placa_escribir_memoria(servicio->jid, tramo->direccion_fisica, tramo->tamano, buffer);
        free(buffer);
    }
    fclose(archivo);
    free(path);
}

void ejecutar_labeler(t_servicio* servicio){
    log_info(loggerPLAN, "## (%u) Ingrese %u caracteres: ", servicio->jid, servicio->tamano_total);
    char* input = recibir_input_teclado(servicio->tamano_total);
    int offset_lectura = 0; // sirve para saber que porcion del string ya escribimos

    for( int i = 0; i < list_size(servicio->tramos) ; i++){
        t_tramo* tramo = list_get(servicio->tramos, i);
        void* chunk = malloc(tramo->tamano);
        memcpy(chunk, input + offset_lectura, tramo->tamano);
        placa_escribir_memoria(servicio->jid, tramo->direccion_fisica, tramo->tamano, chunk);
        offset_lectura += tramo->tamano;
        free(chunk);
    }

    free(input);
}

void ejecutar_report(t_servicio* servicio){
    FILE* archivo = fopen(configPLAN->path_reportes, "a"); // a: append

    for( int i = 0 ; i < list_size(servicio->tramos) ; i++ ){
        t_tramo* tramo = list_get(servicio->tramos, i);
        void* buffer = placa_escribir_memoria(servicio->jid, tramo->direccion_fisica, tramo->tamano);

        log_info(loggerPLAN, "## (%u) - Escribiendo reporte en: %s", servicio->jid, configPLAN->path_reportes);
        // el de arriba escribe en el logger del planificador, y el de abajo escribe en el archivo, pide ambas el enunciado
        fprintf(archivo, "## (%u) - ", servicio->jid);

        for( int j = 0 ; j < tramo->tamano ; j++ ){
            fprintf(archivo, "%02X", (uint8_t* buffer[j]));
        }
        fprintf(archivo, "\n");
        free(buffer);
    }

    fclose(archivo);
}

//---------------------------------- HILO DE CADA SERVICIO ------------------------------------------------

void* hilo_labeler(){
    while(1){
        t_servicio* servicio = desencolar_servicio(&cola_labeler);
        log_info(loggerPLAN, "## (%u) - Inicia labeler...", servicio->jid);
        ejercutar_labeler(servicio);
        finalizar_servicio(servicio, "Labeler");    
    }
    return NULL;
}

void* hilo_loader(){
    while (1){
        t_servicio* servicio = desencolar_servicio(&cola_loader);
        log_info(loggerPLAN, "## (%u) - Inicia loader...", servicio->jid);
        ejecutar_loader(servicio);
        finalizar_servicio(servicio, "Loader");
    }
    return NULL;
}

void* hilo_logger(){
    while(1){
        t_servicio* servicio = desencolar_servicio(&cola_logger);
        log_info(loggerPLAN, "## (%u) - Inicia logger...", servicio->jid);
        ejecutar_report(servicio);
        finalizar_servicio(servicio, "Logger");
    }
    return NULL;
}