#include "ofload.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <pthread.h>

#include "utilsPlaca/configPlaca.h"

bool offload_tiene_espacio(uint32_t cant_paginas_nuevas) {
    // TODO: Verificar si el archivo/bloques de swap tienen espacio suficiente
    (void)cant_paginas_nuevas; // Silencia warning de parámetro sin usar
    return true;
}

void offload_reservar_pagina(uint32_t jid, uint32_t idx) {
    // TODO: Asignar un bloque en el swap para la tupla (jid, idx)
    (void)jid;
    (void)idx;
}

void offload_liberar_pagina(uint32_t jid, uint32_t idx) {
    // TODO: Marcar el bloque como libre
    (void)jid;
    (void)idx;
}

void offload_leer_pagina(uint32_t jid, uint32_t idx, void* buffer_destino) {
    // TODO: Leer del archivo/swap al buffer aplicando el RETARDO_OFFLOAD
    (void)jid;
    (void)idx;
    (void)buffer_destino;
}

void offload_escribir_pagina(uint32_t jid, uint32_t idx, const void* buffer_origen) {
    // TODO: Volcar buffer_origen al bloque de swap aplicando el RETARDO_OFFLOAD
    (void)jid;
    (void)idx;
    (void)buffer_origen;
}