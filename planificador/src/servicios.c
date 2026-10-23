#include "servicios.h"

void encolar_servicio(t_servicio* servicio){
    queue_push(cola_servicios->cola, servicio);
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
        memcpy(input, raw_input, len_input);
        memset(input, '\0', tam_bytes - len_input);
        log_info(loggerPLAN, "Comando ingresado: %.*s", tam_bytes, input);
    }
    free(raw_input);
    return input;
}

void loader(void* archivo, int tamano, int direccion_fisica){

}

void labeler(int tamano, int direccion_fisica){
    char* input = recibir_input_teclado(tamano);
    escribir_memoria_job(input, direccion_fisica);
}

void report(int tamano, int direccion_fisica){

}