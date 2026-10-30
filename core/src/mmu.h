#ifndef MMU_H_
#define MMU_H_
 
#include <stdint.h>
#include <stdbool.h>
#include <commons/log.h>
#include <commons/collections/list.h>
#include <utils/paquete.h>
 
typedef struct {
uint32_t dir_fisica;
uint32_t tamanio;
} t_par_fisico;
 // obtiene el marco correspondiente a un nro de pagina de un job, devuelve true si lo obtuvo, false si hubo page fault y en ese caso devuelve el nro de pagina en pagina_fault
bool mmu_obtener_marco(int socketPlaca, uint32_t jid, uint32_t nro_pagina, uint32_t* marco_out, uint32_t* pagina_fault);

 //traduce un rango logico a una lista de pares fisicos, devuelve true si lo obtuvo, false si hubo page fault y en ese caso devuelve el nro de pagina en pagina_fault
bool mmu_traducir_rango(int socketPlaca, uint32_t jid, uint32_t dir_logica, uint32_t tamanio, t_list** pares_out, uint32_t* pagina_fault);

 //lee un uint32_t de memoria, devuelve true si lo obtuvo, false si hubo page fault y en ese caso devuelve el nro de pagina en pagina_fault
bool mmu_leer_uint32(int socketPlaca, uint32_t jid, uint32_t dir_logica, uint32_t* valor_out, uint32_t* pagina_fault, t_log* logger);

 //escribe un uint32_t en memoria, devuelve true si lo obtuvo, false si hubo page fault y en ese caso devuelve el nro de pagina en pagina_fault
bool mmu_escribir_uint32(int socketPlaca, uint32_t jid, uint32_t dir_logica, uint32_t valor, uint32_t* pagina_fault, t_log* logger);

 // desbloquea todas las paginas de un job en la placa
void mmu_deslock(int socketPlaca, uint32_t jid);
 
#endif /* MMU_H_ */