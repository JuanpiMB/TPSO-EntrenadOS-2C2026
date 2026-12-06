#include "servicios.h"

char* recibir_input_teclado(int tam_bytes){
    char* raw_input = string_new();
    int len_raw_input = 0;
    char* input = calloc(tam_bytes, sizeof(char));

    while(len_raw_input < tam_bytes){
        char* linea = readline(">");
        if (linea == NULL) {
            log_warning(loggerPLAN, "No se realizo la escritura porque no se completo");
            free(raw_input);
            free(linea);
            return NULL;
        }
        string_append(&raw_input, linea);
        free(linea);
        len_raw_input = string_length(raw_input);
        int caracteres_restantes = tam_bytes - len_raw_input;
        if (caracteres_restantes > 0) log_warning(loggerPLAN, "Faltan %d caracteres", caracteres_restantes);
    }

    if (len_raw_input > tam_bytes) log_warning(loggerPLAN, "El comando ingresado excede el tamaño máximo permitido de %d bytes. Se truncará el comando a %d bytes.",
        tam_bytes, tam_bytes);

    memcpy(input, raw_input, tam_bytes);
    free(raw_input);
    return input;
}

//-----------------------------FINALIZACION SERVICIO-----------------------------------

void destruir_servicio(void* elem){
    if (elem != NULL){
        t_servicio* servicio = (t_servicio*) elem;
        free(servicio->nombre_archivo);
        if (servicio->tramos != NULL){
            list_destroy_and_destroy_elements(servicio->tramos, free);
        }
        free(servicio);
    }
}

static void finalizar_servicio(t_servicio* servicio, const char* nombre_servicio){
    placa_solicitar(PLAN_PLACA_DESLOCK_PAGINAS, servicio->jid, NULL, -1);
    log_info(loggerPLAN, "## (%u) Envio de desloqueo de paginas", servicio->jid);

    finalizar_cola_bloq(nombre_servicio, servicio->jid);

    destruir_servicio(servicio);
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
    usleep((configPLAN->retardo_loader)*1000);

    for(int i = 0 ; i < list_size(servicio->tramos) ; i++){
        t_tramo* tramo = list_get(servicio->tramos, i);

        void* buffer = malloc(tramo->tamano); // necesitamos un buffer que sea el que guarde temporalmente los datos que vamos leyendo por cada tramo, luego se libera y se vuelve a hacer cn cada trmo
        size_t leidos = fread(buffer, 1, tramo->tamano, archivo);
        if (leidos < tramo->tamano){
            log_error(loggerPLAN, "Se leyeron %zu Bytes, que son menos que los %u que se esperaban leer. JID: %u y archivo %s", leidos, tramo->tamano, servicio->jid, path);
            free(buffer);
            break;
        }

        if (!placa_escribir_memoria(servicio->jid, tramo->direccion_fisica, tramo->tamano, buffer)){
            log_error(loggerPLAN, "No se pudo escribir en memoria la direccion fisica %u del Job %u", tramo->direccion_fisica, servicio->jid);
            free(buffer);
            break;
        }
        free(buffer);
    }
    fclose(archivo);
    free(path);
}

void ejecutar_labeler(t_servicio* servicio){
    log_info(loggerPLAN, "## (%u) - Ingrese %u caracteres: ", servicio->jid, servicio->tamano_total);
    char* input = recibir_input_teclado(servicio->tamano_total);
    if (input == NULL){
        log_warning(loggerPLAN, "No se realizo la escritura de datos");
        return;
    }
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
    if (archivo == NULL){
        log_error(loggerPLAN, "No se pudo abrir el archivo de reportes: %s", configPLAN->path_reportes);
        return;
    }

    log_info(loggerPLAN, "## (%u) - Escribiendo reporte en: %s", servicio->jid, configPLAN->path_reportes);
    fprintf(archivo, "## (%u) - ", servicio->jid);

    for (int i = 0; i < list_size(servicio->tramos); i++){
        t_tramo* tramo = list_get(servicio->tramos, i);
        void* buffer = placa_leer_memoria(servicio->jid, tramo->direccion_fisica, tramo->tamano);
        if (buffer == NULL){
            log_error(loggerPLAN, "No se pudo leer memoria física %u del Job %u para reporte", tramo->direccion_fisica, servicio->jid);
            break;
        }

        for (int j = 0 ; j < tramo->tamano ; j++){
            fprintf(archivo, "%02X", ((uint8_t*)buffer)[j]);
        }
        free(buffer);
    }

    fprintf(archivo, "\n");
    fclose(archivo);
}

//---------------------------------- HILO DE CADA SERVICIO ------------------------------------------------

void* hilo_labeler(void* arg){
    (void)arg;
    while(1){
        t_servicio* servicio = cola_bloq_desencolar(&cola_labeler);
        log_info(loggerPLAN, "## (%u) - Inicia labeler...", servicio->jid);
        ejecutar_labeler(servicio);
        finalizar_servicio(servicio, "Labeler");    
    }
    return NULL;
}

void* hilo_loader(void* arg){
    (void)arg;
    while (1){
        t_servicio* servicio = cola_bloq_desencolar(&cola_loader);
        log_info(loggerPLAN, "## (%u) - Inicia loader...", servicio->jid);
        ejecutar_loader(servicio);
        finalizar_servicio(servicio, "Loader");
    }
    return NULL;
}

void* hilo_logger(void* arg){
    (void)arg;
    while(1){
        t_servicio* servicio = cola_bloq_desencolar(&cola_logger);
        log_info(loggerPLAN, "## (%u) - Inicia logger...", servicio->jid);
        ejecutar_report(servicio);
        finalizar_servicio(servicio, "Logger");
    }
    return NULL;
}