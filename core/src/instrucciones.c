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

bool ejecutar_FORWARD(int socketPlaca, t_registros_core* regs, char* reg_pesos, char* reg_entrada, char* reg_salida, char* reg_acum, uint32_t jid, uint32_t* pagina_fault, t_log* logger) {
log_info(logger, "## JID: %u - Ejecutando: FORWARD - %s %s %s %s", jid, reg_pesos, reg_entrada, reg_salida, reg_acum);

uint32_t dir_pesos   = obtener_registro(regs, reg_pesos);

uint32_t dir_entrada = obtener_registro(regs, reg_entrada);

uint32_t dir_salida  = obtener_registro(regs, reg_salida);

//en forward leemos e1 y e2 calculamos e3 y lo escribimos en salida, ademas de actualizar el acumulador

uint32_t e1, e2;
if (!mmu_leer_uint32(socketPlaca, jid, dir_pesos,   &e1, pagina_fault, logger)) return false;
if (!mmu_leer_uint32(socketPlaca, jid, dir_entrada, &e2, pagina_fault, logger)) return false;

regs->E1 = e1;
regs->E2 = e2;
uint32_t acum = obtener_registro(regs, reg_acum) + e1 * e2;
escribir_registro(regs, reg_acum, acum);
regs->E3 = acum;

if (!mmu_escribir_uint32(socketPlaca, jid, dir_salida, regs->E3, pagina_fault, logger)) return false;

return true;
}

//en backward leemos e1 y e2 calculamos e3 y lo escribimos en grad, ademas de actualizar el acumulador

bool ejecutar_BACKWARD(int socketPlaca, t_registros_core* regs, char* reg_pesos, char* reg_activ, char* reg_grad, char* reg_acum, uint32_t jid, uint32_t* pagina_fault, t_log* logger) {
log_info(logger, "## JID: %u - Ejecutando: BACKWARD - %s %s %s %s", jid, reg_pesos, reg_activ, reg_grad, reg_acum);

uint32_t dir_pesos = obtener_registro(regs, reg_pesos);
uint32_t dir_activ = obtener_registro(regs, reg_activ);
uint32_t dir_grad  = obtener_registro(regs, reg_grad);

uint32_t e1, e2;
if (!mmu_leer_uint32(socketPlaca, jid, dir_pesos, &e1, pagina_fault, logger)) return false;
if (!mmu_leer_uint32(socketPlaca, jid, dir_activ, &e2, pagina_fault, logger)) return false;

regs->E1 = e1;
regs->E2 = e2;
uint32_t acum = obtener_registro(regs, reg_acum) - e1 * e2;
escribir_registro(regs, reg_acum, acum);
regs->E3 = acum;

if (!mmu_escribir_uint32(socketPlaca, jid, dir_grad, regs->E3, pagina_fault, logger)) return false;

return true;
}

//en update leemos e1, e2 y e3, calculamos e2 y e3 y los escribimos en estado y pesos respectivamente

bool ejecutar_UPDATE(int socketPlaca, t_registros_core* regs,
   char* reg_grad, char* reg_estado, char* reg_pesos,
   uint32_t jid, uint32_t* pagina_fault, t_log* logger) {
log_info(logger, "## JID: %u - Ejecutando: UPDATE - %s %s %s",
jid, reg_grad, reg_estado, reg_pesos);

uint32_t dir_grad   = obtener_registro(regs, reg_grad);
uint32_t dir_estado = obtener_registro(regs, reg_estado);
uint32_t dir_pesos  = obtener_registro(regs, reg_pesos);

uint32_t e1, e2, e3;
if (!mmu_leer_uint32(socketPlaca, jid, dir_grad,   &e1, pagina_fault, logger)) return false;
if (!mmu_leer_uint32(socketPlaca, jid, dir_estado, &e2, pagina_fault, logger)) return false;
if (!mmu_leer_uint32(socketPlaca, jid, dir_pesos,  &e3, pagina_fault, logger)) return false;

regs->E1 = e1;
regs->E2 = e2;
regs->E3 = e3;

regs->E2 = (regs->E2 + regs->E1) / 2;

regs->E3 = regs->E3 - regs->E2;

// aca escribo e2 en estado y e3 en pesos
if (!mmu_escribir_uint32(socketPlaca, jid, dir_estado, regs->E2, pagina_fault, logger)) return false;
if (!mmu_escribir_uint32(socketPlaca, jid, dir_pesos,  regs->E3, pagina_fault, logger)) return false;

return true;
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