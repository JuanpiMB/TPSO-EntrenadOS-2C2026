#include "registros.h"
#include <stdlib.h>
 
void inicializar_registros(t_registros_core* regs) {
    regs->PC = 0;
    regs->P0 = 0;
    regs->P1 = 0;
    regs->P2= 0;
    regs->P3= 0;
    regs->P4 = 0; 
    regs->P5 = 0;
    
    regs->AX = 0; 
    regs->BX = 0; 
    regs->CX = 0; 
    regs->DX = 0;
    
    regs->E1 = 0; 
    regs->E2 = 0; 
    regs->E3=0;
}
 
uint32_t obtener_registro(t_registros_core* regs, char* nombre) {
    if (strcmp(nombre, "PC") == 0) 
    return regs->PC;
    
    if (strcmp(nombre, "P0") == 0) 
        return regs->P0;
    if(strcmp(nombre, "P1") == 0) return regs->P1;
    if (strcmp(nombre, "P2") == 0) return regs->P2;
    if (strcmp(nombre, "P3") == 0) 
        return regs->P3;
    if (strcmp(nombre, "P4") == 0) return regs->P4;
    if (strcmp(nombre, "P5") == 0) return regs->P5;
    
    if (strcmp(nombre, "AX") == 0) return regs->AX;
    if(strcmp(nombre, "BX") == 0) 
        return regs->BX;
    if (strcmp(nombre, "CX") == 0) return regs->CX;
    if (strcmp(nombre, "DX") == 0) return regs->DX;
    
    if (strcmp(nombre, "E1") == 0) return regs->E1;
    if (strcmp(nombre, "E2") == 0) return regs->E2;
    if (strcmp(nombre, "E3") == 0) 
        return regs->E3;
        
    return 0;
}
 
void escribir_registro(t_registros_core* regs, char* nombre, uint32_t valor) {
    if (strcmp(nombre, "PC") == 0) { 
        regs->PC = valor; 
        return; 
    }

    if (strcmp(nombre, "P0") == 0) {
    regs->P0 = valor;
    return;
    }

    if (strcmp(nombre, "P1") == 0) { 
        regs->P1 = valor; 
    return; 
    }

    if(strcmp(nombre, "P2") == 0) { 
        regs->P2 = valor; 
      return; 
    }

    if (strcmp(nombre, "P3") == 0) {
        regs->P3 = valor; 
     return; 
    }
    if (strcmp(nombre, "P4") == 0) { 
        regs->P4 = valor; 
        return; 
    }

    if (strcmp(nombre, "P5") == 0) { 
        regs->P5 = valor; 
        return; 
    }
 
    if (strcmp(nombre, "AX") == 0) { 
        regs->AX = valor; 
        return; }

    if (strcmp(nombre, "BX") == 0) { 
        regs->BX = valor; 
        return; 
    }
    if (strcmp(nombre, "CX") == 0) { 
        regs->CX = valor; 
        return; }
    if (strcmp(nombre, "DX") == 0) { 
        regs->DX = valor; 
        return; }
    
    if (strcmp(nombre, "E1") == 0) { 
        regs->E1 = valor; 
        return; 
    }
    if (strcmp(nombre, "E2") == 0) {
         regs->E2 = valor; 
         return; }
    if (strcmp(nombre, "E3") == 0) { 
        regs->E3 = valor; 
        return; 
    }
}
 
bool es_registro(char* nombre) {
    const char* regs[] = {"PC","P0","P1","P2","P3","P4","P5", "AX","BX","CX","DX","E1","E2","E3", NULL};
    
    for (int i = 0; regs[i] != NULL; i++) 
        if (strcmp(nombre, regs[i]) == 0) 
            return true;
    
    return false;
}
 
uint32_t resolver_valor(t_registros_core* regs, char* param) {
    if(es_registro(param)) {
        return obtener_registro(regs, param);
    }
    return (uint32_t) atoi(param);
}