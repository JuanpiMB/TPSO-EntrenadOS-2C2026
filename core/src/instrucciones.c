#include "instrucciones.h"
#include <stdlib.h>
#include <string.h>
#include <commons/log.h>
 
void ejecutar_NOOP(t_registros_core* regs, uint32_t jid, t_log* logger) {
    log_info(logger, "## JID: %u - Ejecutando: NOOP", jid);
}
 
  void ejecutar_SET(t_registros_core* regs, char* reg, char* valor_str, uint32_t jid, t_log* logger) {
    uint32_t valor = resolver_valor(regs, valor_str);
     escribir_registro(regs, reg, valor);
    log_info(logger, "## JID: %u - Ejecutando: SET - %s %s", jid, reg, valor_str);
 }
 
void ejecutar_SUM(t_registros_core* regs, char* reg, char* valor_str, uint32_t jid, t_log* logger) {
    uint32_t actual = obtener_registro(regs, reg);
    uint32_t valor  = resolver_valor(regs, valor_str);
    escribir_registro(regs, reg, actual + valor);
    log_info(logger, "## JID: %u - Ejecutando: SUM - %s %s", jid, reg, valor_str);
}
 
void ejecutar_SUB(t_registros_core* regs, char* reg, char* valor_str, uint32_t jid, t_log* logger) {
    uint32_t actual = obtener_registro(regs, reg);
    uint32_t valor  = resolver_valor(regs, valor_str);
    escribir_registro(regs, reg, actual - valor);
    log_info(logger, "## JID: %u - Ejecutando: SUB - %s %s", jid, reg, valor_str);
}
 
// va a devolver true si modifica el PC
bool ejecutar_JNZ(t_registros_core* regs, char* reg, char* instruccion, uint32_t jid, t_log* logger) {
    log_info(logger, "## JID: %u - Ejecutando: JNZ - %s %s", jid, reg, instruccion);
    if (obtener_registro(regs, reg) != 0) {
        regs->PC = (uint32_t) atoi(instruccion);
        return true;
     }
    return false;
}
 
// exit no va a devolvver nada, bloquea el job dsps devuelve el contexto y el motivo al plani
void syscall_exit(int socketPlan, t_registros_core* regs, uint32_t jid, t_log* logger) {
    log_info(logger, "## JID: %u - Ejecutando: EXIT", jid);
}
 
// no bloquea ni devueelve nada, manda al plani y espera el ok
void syscall_init_job(int socketPlan, t_registros_core* regs, char* archivo, uint32_t jid, t_log* logger) {
    log_info(logger, "## JID: %u - Ejecutando: INIT_JOB - %s", jid, archivo);
 
   t_paquete* p = crear_paquete(SYSCALL_INIT_JOB);
agregar_a_paquete(p, &jid, sizeof(uint32_t));
 agregar_a_paquete(p, archivo, strlen(archivo) + 1);
enviar_paquete(p, socketPlan);
 eliminar_paquete(p);
 recibir_operacion(socketPlan);
}