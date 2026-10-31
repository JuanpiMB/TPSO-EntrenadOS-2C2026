#ifndef SYSCALLS_H_
#define SYSCALLS_H_
 
#include <stdbool.h>
#include <stdint.h>
#include <commons/log.h>
#include "registros.h"
 

typedef enum {
    SYSCALL_CONTINUA, // no bloqueante terminada: el Job sigue en este Core
    SYSCALL_JOB_DEVUELTO, // bloqueante/EXIT: el Job ya fue devuelto al Plani
    SYSCALL_PAGE_FAULT, // fallo la traduccion: devolver el Job por Page fault
    SYSCALL_JOB_FINALIZADO // el Plani finalizo el Job
} t_resultado_syscall;
 
//no bloqueantes: mandan la syscall, esperan respuesta y siguen
t_resultado_syscall syscall_init_job(int socketPlan, char* archivo, uint32_t jid, t_log* logger);
t_resultado_syscall syscall_alloc(int socketPlan, t_registros_core* regs, char* reg_dir, char* tamanio, uint32_t jid, t_log* logger);
t_resultado_syscall syscall_free(int socketPlan, t_registros_core* regs, char* reg_dir, uint32_t jid, t_log* logger);
 
//bloqueantes sobre memoria
//[dir_fisica; tamaño] y devuelven el job (paginas quedan lockeadas
t_resultado_syscall syscall_load_batch(int socketPlan, int socketPlaca, t_registros_core* regs, char* archivo, char* reg_dir, char* reg_tam, uint32_t jid, uint32_t* pagina_fault, t_log* logger);
t_resultado_syscall syscall_label(int socketPlan, int socketPlaca, t_registros_core* regs, char* reg_dir, char* reg_tam, uint32_t jid, uint32_t* pagina_fault, t_log* logger);
t_resultado_syscall syscall_report(int socketPlan, int socketPlaca, t_registros_core* regs, char* reg_dir, char* reg_tam, uint32_t jid, uint32_t* pagina_fault, t_log* logger);
t_resultado_syscall syscall_save_checkpoint(int socketPlan, int socketPlaca, t_registros_core* regs, char* nombre, char* reg_dir, char* reg_tam, uint32_t jid, uint32_t* pagina_fault, t_log* logger);
t_resultado_syscall syscall_load_checkpoint(int socketPlan, int socketPlaca, t_registros_core* regs, char* nombre, char* reg_dir, char* reg_tam, uint32_t jid, uint32_t* pagina_fault, t_log* logger);
 
//bloqueantes sin memoria
t_resultado_syscall syscall_delete_checkpoint(int socketPlan, t_registros_core* regs, char* nombre, uint32_t jid, t_log* logger);
t_resultado_syscall syscall_exit(int socketPlan, t_registros_core* regs, uint32_t jid, t_log* logger);

bool consumir_interrupcion_pendiente(void);
 
#endif /* SYSCALLS_H_ */