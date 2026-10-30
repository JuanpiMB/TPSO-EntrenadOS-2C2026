#include "mmu.h"
#include "utilsCore/configCore.h"
#include <stdlib.h>
#include <string.h>
#include <commons/log.h>
 
extern t_log* loggerCORE;
 
//Pedir marco a la Placa 
bool mmu_obtener_marco(int socketPlaca, uint32_t jid, uint32_t nro_pagina, uint32_t* marco_out, uint32_t* pagina_fault) {
    t_paquete* p = crear_paquete(CORE_PLACA_OBTENER_MARCO);
    agregar_a_paquete(p, &jid, sizeof(uint32_t));
    agregar_a_paquete(p, &nro_pagina, sizeof(uint32_t));
    enviar_paquete(p, socketPlaca);
    eliminar_paquete(p);
 
    int op = recibir_operacion(socketPlaca);
 
    if (op == PLACA_CORE_MARCO) {
     int size;
    void* buf = recibir_buffer(&size, socketPlaca);
     int desp = sizeof(int); 
     memcpy(marco_out, buf + desp, sizeof(uint32_t));
     free(buf);
        return true;
    }
 
    *pagina_fault = nro_pagina;
    return false;
}
 
//Traducir rango logico a pares fisicos 
bool mmu_traducir_rango(int socketPlaca, uint32_t jid, uint32_t dir_logica, uint32_t tamanio, t_list** pares_out, uint32_t* pagina_fault) {
    int tam_pagina = configCORE->tam_pagina;
    *pares_out = list_create();
 
    uint32_t bytes_restantes = tamanio;
    uint32_t dir_actual = dir_logica;
 
    while (bytes_restantes > 0){
        uint32_t nro_pagina = dir_actual / tam_pagina;
        uint32_t desplazamiento = dir_actual % tam_pagina;
        uint32_t bytes_en_pagina = tam_pagina - desplazamiento;
        uint32_t bytes_a_leer = bytes_en_pagina < bytes_restantes ? bytes_en_pagina : bytes_restantes;
 
        uint32_t marco;
        if (!mmu_obtener_marco(socketPlaca, jid, nro_pagina, &marco, pagina_fault)) {
            // Page Fault, liberar lista ya construida
            list_destroy_and_destroy_elements(*pares_out, free);
            *pares_out = NULL;
            return false;
        }
 
    uint32_t dir_fisica = marco * tam_pagina + desplazamiento;
 
    t_par_fisico* par = malloc(sizeof(t_par_fisico));
    par->dir_fisica = dir_fisica;
    par->tamanio = bytes_a_leer;
        list_add(*pares_out, par);
 
        dir_actual += bytes_a_leer;
        bytes_restantes -= bytes_a_leer;
    }
 
    return true;
}
 

bool mmu_leer_uint32(int socketPlaca, uint32_t jid, uint32_t dir_logica, uint32_t* valor_out, uint32_t* pagina_fault, t_log* logger) {
    t_list* pares;
    if (!mmu_traducir_rango(socketPlaca, jid, dir_logica, sizeof(uint32_t), &pares, pagina_fault))
     return false;
 
    // Para un uint32_t siempre es un solo par
    t_par_fisico* par = list_get(pares, 0);
 
    t_paquete* p = crear_paquete(CORE_PLACA_LEER);
    agregar_a_paquete(p, &jid, sizeof(uint32_t));
    agregar_a_paquete(p, &par->dir_fisica, sizeof(uint32_t));
    agregar_a_paquete(p, &par->tamanio, sizeof(uint32_t));
    enviar_paquete(p, socketPlaca);
    eliminar_paquete(p);
 
    log_info(logger, "## JID: %u - Acción: Lectura - Dirección Física: %u - Tamaño: %u", jid, par->dir_fisica, par->tamanio);
 
    int op = recibir_operacion(socketPlaca);
    if (op == PLACA_CORE_DATOS){
        int size;
     void* buf = recibir_buffer(&size, socketPlaca);
    int desp = sizeof(int); 
        memcpy(valor_out, buf + desp, sizeof(uint32_t));
        free(buf);
    }
 
    list_destroy_and_destroy_elements(pares, free);
    return true;
}
 
// aca escribimos un uint32_t en la placa ya que en uint32_t siempre es un solo par, no hace falta recorrer la lista, si hay page fault devuelve false y el nro de pagina en pagina_fault  
bool mmu_escribir_uint32(int socketPlaca, uint32_t jid, uint32_t dir_logica, uint32_t valor, uint32_t* pagina_fault, t_log* logger) {
    t_list* pares;
    if (!mmu_traducir_rango(socketPlaca, jid, dir_logica, sizeof(uint32_t), &pares, pagina_fault))
        return false;
 

     t_par_fisico* par = list_get(pares, 0);
 
    t_paquete* p = crear_paquete(CORE_PLACA_ESCRIBIR);
    agregar_a_paquete(p, &jid, sizeof(uint32_t));
    agregar_a_paquete(p, &par->dir_fisica, sizeof(uint32_t));
    agregar_a_paquete(p, &par->tamanio, sizeof(uint32_t));
    agregar_a_paquete(p, &valor, sizeof(uint32_t));
    enviar_paquete(p, socketPlaca);
    eliminar_paquete(p);
 
  log_info(logger, "## JID: %u - Acción: Escritura - Dirección Física: %u - Tamaño: %u", jid, par->dir_fisica, par->tamanio);
 
    recibir_operacion(socketPlaca); // esperar confirmación de escritura
    list_destroy_and_destroy_elements(pares, free); 
    return true;
}
 
// avisar a la placa que ya no se va a usar el job y que puede liberar sus recursos
void mmu_deslock(int socketPlaca, uint32_t jid) {
    t_paquete* p = crear_paquete(CORE_PLACA_DESLOCK_PAGINAS);
    agregar_a_paquete(p, &jid, sizeof(uint32_t));
    enviar_paquete(p, socketPlaca);
    eliminar_paquete(p);
}