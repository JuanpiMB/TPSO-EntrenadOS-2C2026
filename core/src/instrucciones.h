#ifndef INSTRUCCIONES_H_
#define INSTRUCCIONES_H_
 
#include <stdbool.h>
#include <commons/log.h>
#include "registros.h"
#include "mmu.h"
#include <utils/paquete.h>
 
// estas son las intrucciones q no necesittan memoria
void ejecutar_NOOP(t_registros_core* regs, uint32_t jid, t_log* logger);
void ejecutar_SET(t_registros_core* regs, char* reg, char* valor, uint32_t jid, t_log* logger);
void ejecutar_SUM(t_registros_core* regs, char* reg, char* valor, uint32_t jid, t_log* logger);
void ejecutar_SUB(t_registros_core* regs, char* reg, char* valor, uint32_t jid, t_log* logger);
bool ejecutar_JNZ(t_registros_core* regs, char* reg, char* instruccion, uint32_t jid, t_log* logger);
 
// FORWARD acumulador = acumulador + e1*e2  nos devuelve e3  escribe e3 en salida
bool ejecutar_FORWARD(int socketPlaca, t_registros_core* regs,
    char* reg_pesos, char* reg_entrada, char* reg_salida, char* reg_acum,
    uint32_t jid, uint32_t* pagina_fault, t_log* logger);

// BACKWARD acumulador = acumulador - e1*e2 nos devuelve e3  escribe e3 en grad
bool ejecutar_BACKWARD(int socketPlaca, t_registros_core* regs,
     char* reg_pesos, char* reg_activ, char* reg_grad, char* reg_acum,
     uint32_t jid, uint32_t* pagina_fault, t_log* logger);

// UPDATE e2 = (e2+e1)/2  e3 = e3-e2  escribe e2 en estado e3 en pesos
bool ejecutar_UPDATE(int socketPlaca, t_registros_core* regs,
   char* reg_grad, char* reg_estado, char* reg_pesos,
   uint32_t jid, uint32_t* pagina_fault, t_log* logger);

// syscalls 
void syscall_exit (int socketPlan, t_registros_core* regs, uint32_t jid, t_log* logger);
void syscall_init_job (int socketPlan, t_registros_core* regs, char* archivo, uint32_t jid, t_log* logger);
 
#endif /* INSTRUCCIONES_H_ */