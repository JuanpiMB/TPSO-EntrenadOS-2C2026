#ifndef REGISTROS_H_
#define REGISTROS_H_
 
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
 

// estos son todos los registros
typedef struct {
    uint32_t PC;
    uint32_t P0;
    uint32_t P1;
    uint32_t P2;
    uint32_t P3;
    uint32_t P4;
    uint32_t P5;
    uint32_t AX;
    uint32_t BX;
    uint32_t CX;
    uint32_t DX;
    uint32_t E1;
    uint32_t E2;
    uint32_t E3;
} t_registros_core;
 

uint32_t obtener_registro(t_registros_core* regs, char* nombre); //devuelve el valor del registro, si no existe devuelve 0
 
void escribir_registro(t_registros_core* regs, char* nombre, uint32_t valor); //escribe el valor en el registro, si no existe no hace nada
 
bool es_registro(char* nombre); // si es un nombre valido de regisdtro entonces vca a retornar true
 
uint32_t resolver_valor(t_registros_core* regs, char* param); // si es parametro retorna su valor y sino lo va a convertir
 

void inicializar_registros(t_registros_core* regs); // arrancan todos en 0
 
#endif /* REGISTROS_H_ */