#ifndef INSTRUCCIONES_H_
#define INSTRUCCIONES_H_
 
#include <stdbool.h>
#include <commons/log.h>
#include "registros.h"
#include <utils/paquete.h>
 
// estas son las intrucciones q no necesittan memoria
void ejecutar_NOOP(t_registros_core* regs, uint32_t jid, t_log* logger);
void ejecutar_SET(t_registros_core* regs, char* reg, char* valor, uint32_t jid, t_log* logger);
void ejecutar_SUM(t_registros_core* regs, char* reg, char* valor, uint32_t jid, t_log* logger);
void ejecutar_SUB(t_registros_core* regs, char* reg, char* valor, uint32_t jid, t_log* logger);
bool ejecutar_JNZ(t_registros_core* regs, char* reg, char* instruccion, uint32_t jid, t_log* logger);
 
// syscalls sin memoria
void syscall_exit (int socketPlan, t_registros_core* regs, uint32_t jid, t_log* logger);
void syscall_init_job (int socketPlan, t_registros_core* regs, char* archivo, uint32_t jid, t_log* logger);
 
#endif /* INSTRUCCIONES_H_ */