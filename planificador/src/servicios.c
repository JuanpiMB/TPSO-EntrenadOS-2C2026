#include "servicios.h"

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