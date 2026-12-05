#include "syscalls.h"
#include "ciclo.h"
#include "mmu.h"
#include <utils/paquete.h>
#include <stdlib.h>
#include <string.h>
 
// Espera la respuesta del Planificador a una syscall no bloqueante.
static int esperar_respuesta_plan(int socketPlan, void** buf_out) {
    while (true) {
        int op = recibir_operacion(socketPlan);
        if (op == -1) {
          *buf_out = NULL;
         return -1;
      }
 
        int size;
        void* buf = recibir_buffer(&size, socketPlan);
 
        *buf_out = buf;
        return op;
    }
}
 
// Respuesta de las syscalls no bloqueantes que solo contestan "OK"
static t_resultado_syscall esperar_ok(int socketPlan, char* syscall, uint32_t jid, t_log* logger) {
    void* buf;
    int op = esperar_respuesta_plan(socketPlan, &buf);
    log_info(logger, "DEBUG: Operación recibida del planificador: %d", op);
    free(buf);
 
    if (op == PLAN_CORE_SYSCALL_OK) return SYSCALL_CONTINUA;
    
    if(op == RESPUESTA_ERROR){
        log_warning(logger, "## JID: %u - %s: operación rechazada por el Planificador", jid, syscall);
        return SYSCALL_CONTINUA; //hay que contemplar el caso de que plani devuelva RESPUESTA_ERROR, pero sigue con SYSCALL_CONTINUA porque no es un error FATAL
    }
    
    return SYSCALL_JOB_FINALIZADO;
}
 
//devuelve el Job tras una syscall bloqueante. El PC se incrementa ANTES, asi el job retoma en la instruccion siguiente cuando vuelva a EXEC.

static void devolver_bloqueado(int socketPlan, t_registros_core* regs, uint32_t jid) {
 regs->PC++;
 devolver_job(socketPlan, regs, jid, MOTIVO_SYSCALL_BLOQ);
}
 

//No bloqueantes

t_resultado_syscall syscall_init_job(int socketPlan, char* archivo, uint32_t jid, t_log* logger) {
 log_info(logger, "## JID: %u - Ejecutando: INIT_JOB - %s", jid, archivo);
 
    t_paquete* p = crear_paquete(SYSCALL_INIT_JOB);
    agregar_a_paquete(p, &jid, sizeof(uint32_t));
    agregar_a_paquete(p, archivo, strlen(archivo) + 1);
    enviar_paquete(p, socketPlan);
    eliminar_paquete(p);
 
    void* buf;
    int op = esperar_respuesta_plan(socketPlan, &buf);
    free(buf);
    if (op == PLAN_CORE_SYSCALL_OK) return SYSCALL_CONTINUA;
    if (op == RESPUESTA_ERROR) {
        log_warning(logger, "## JID: %u - INIT_JOB: no se pudo crear %s", jid, archivo);
        return SYSCALL_CONTINUA;
    }

    log_warning(logger, "## JID: %u - INIT_JOB: respuesta inesperada del Planificador (%d)", jid, op);
    return SYSCALL_JOB_FINALIZADO;
}
 
t_resultado_syscall syscall_alloc(int socketPlan, t_registros_core* regs, char* reg_dir, char* tamanio_str, uint32_t jid, t_log* logger) {
    log_info(logger, "## JID: %u - Ejecutando: ALLOC - %s %s", jid, reg_dir, tamanio_str);
 
    uint32_t tamanio = resolver_valor(regs, tamanio_str);
 
    t_paquete* p = crear_paquete(SYSCALL_ALLOC);
    agregar_a_paquete(p, &jid, sizeof(uint32_t));
    agregar_a_paquete(p, &tamanio, sizeof(uint32_t));
    enviar_paquete(p, socketPlan);
    eliminar_paquete(p);
 
    void* buf;
    int op = esperar_respuesta_plan(socketPlan, &buf);
 
    if (op == PLAN_CORE_ALLOC_OK) {
        uint32_t dir_logica;
        memcpy(&dir_logica, buf + sizeof(int), sizeof(uint32_t));
        free(buf);
     escribir_registro(regs, reg_dir, dir_logica);
    return SYSCALL_CONTINUA;
    }
 
    free(buf);
    log_warning(logger, "## JID: %u - ALLOC: el Job no pudo reservar memoria", jid);
    devolver_job(socketPlan, regs, jid, MOTIVO_ERROR_ALLOC);
    return SYSCALL_JOB_DEVUELTO;
}
 
t_resultado_syscall syscall_free(int socketPlan, t_registros_core* regs, char* reg_dir, uint32_t jid, t_log* logger) {
    log_info(logger, "## JID: %u - Ejecutando: FREE - %s", jid, reg_dir);
 
    uint32_t dir_logica = resolver_valor(regs, reg_dir);
 
    t_paquete* p = crear_paquete(SYSCALL_FREE);
    agregar_a_paquete(p, &jid, sizeof(uint32_t));
    agregar_a_paquete(p, &dir_logica, sizeof(uint32_t));
    enviar_paquete(p, socketPlan);
    eliminar_paquete(p);
    return esperar_ok(socketPlan, "FREE", jid, logger);
}
 

// bloqueantes sobre memoria
// formato: [jid][nombre (si corresponde)][total][cant_pares][dir_fisica;tamaño]
 
static t_resultado_syscall syscall_memoria_bloqueante(int socketPlan, int socketPlaca, t_registros_core* regs, op_code syscall, char* nombre, char* reg_dir, char* reg_tam, uint32_t jid, uint32_t* pagina_fault) {
    uint32_t dir_logica = resolver_valor(regs, reg_dir);
    uint32_t tamanio = resolver_valor(regs, reg_tam);
 
    // Se traduce TODO antes de devolver el job si falla  Page Fault.
    t_list* pares;
    if (!mmu_traducir_rango(socketPlaca, jid, dir_logica, tamanio, &pares, pagina_fault))
      return SYSCALL_PAGE_FAULT;
 
    t_paquete* p = crear_paquete(syscall);
    agregar_a_paquete(p, &jid, sizeof(uint32_t));
    if (nombre != NULL){
        agregar_a_paquete(p, nombre, strlen(nombre) + 1);
    }
    agregar_a_paquete(p, &tamanio, sizeof(uint32_t));
 
    int cant_pares = list_size(pares);
    agregar_a_paquete(p, &cant_pares, sizeof(int));
    for (int i = 0; i < cant_pares; i++) {
        t_par_fisico* par = list_get(pares, i);
        agregar_a_paquete(p, &par->dir_fisica, sizeof(uint32_t));
        agregar_a_paquete(p, &par->tamanio, sizeof(uint32_t));
    }
    enviar_paquete(p, socketPlan);
    eliminar_paquete(p);
    list_destroy_and_destroy_elements(pares, free);
 
    // Las pginas quedan lockeadas las libera el Plani al terminar
    devolver_bloqueado(socketPlan, regs, jid);
    return SYSCALL_JOB_DEVUELTO;
}
 
t_resultado_syscall syscall_load_batch(int socketPlan, int socketPlaca, t_registros_core* regs, char* archivo, char* reg_dir, char* reg_tam, uint32_t jid, uint32_t* pagina_fault, t_log* logger) {
    log_info(logger, "## JID: %u - Ejecutando: LOAD_BATCH - %s %s %s", jid, archivo, reg_dir, reg_tam);
    return syscall_memoria_bloqueante(socketPlan, socketPlaca, regs, SYSCALL_LOAD_BATCH, archivo, reg_dir, reg_tam, jid, pagina_fault);
}
 
t_resultado_syscall syscall_label(int socketPlan, int socketPlaca, t_registros_core* regs, char* reg_dir, char* reg_tam, uint32_t jid, uint32_t* pagina_fault, t_log* logger) {
    log_info(logger, "## JID: %u - Ejecutando: LABEL - %s %s", jid, reg_dir, reg_tam);
    return syscall_memoria_bloqueante(socketPlan, socketPlaca, regs, SYSCALL_LABEL,  NULL, reg_dir, reg_tam, jid, pagina_fault);
}
 
t_resultado_syscall syscall_report(int socketPlan, int socketPlaca, t_registros_core* regs, char* reg_dir, char* reg_tam, uint32_t jid, uint32_t* pagina_fault, t_log* logger) {
    log_info(logger, "## JID: %u - Ejecutando: REPORT - %s %s", jid, reg_dir, reg_tam);
    return syscall_memoria_bloqueante(socketPlan, socketPlaca, regs, SYSCALL_REPORT, NULL, reg_dir, reg_tam, jid, pagina_fault);
}
 
t_resultado_syscall syscall_save_checkpoint(int socketPlan, int socketPlaca, t_registros_core* regs, char* nombre, char* reg_dir, char* reg_tam, uint32_t jid, uint32_t* pagina_fault, t_log* logger) {
    log_info(logger, "## JID: %u - Ejecutando: SAVE_CHECKPOINT - %s %s %s", jid, nombre, reg_dir, reg_tam);
    return syscall_memoria_bloqueante(socketPlan, socketPlaca, regs, SYSCALL_SAVE_CHECKPOINT, nombre, reg_dir, reg_tam, jid, pagina_fault);
}
 
t_resultado_syscall syscall_load_checkpoint(int socketPlan, int socketPlaca, t_registros_core* regs, char* nombre, char* reg_dir, char* reg_tam, uint32_t jid, uint32_t* pagina_fault, t_log* logger) {
    log_info(logger, "## JID: %u - Ejecutando: LOAD_CHECKPOINT - %s %s %s", jid, nombre, reg_dir, reg_tam);
    return syscall_memoria_bloqueante(socketPlan, socketPlaca, regs, SYSCALL_LOAD_CHECKPOINT, nombre, reg_dir, reg_tam, jid, pagina_fault);
}
 

//bloqueantes sin memoria

 
t_resultado_syscall syscall_delete_checkpoint(int socketPlan, t_registros_core* regs, char* nombre, uint32_t jid, t_log* logger) {
    log_info(logger, "## JID: %u - Ejecutando: DELETE_CHECKPOINT - %s", jid, nombre);
 
 t_paquete* p = crear_paquete(SYSCALL_DELETE_CHECKPOINT);
agregar_a_paquete(p, &jid, sizeof(uint32_t));
agregar_a_paquete(p, nombre, strlen(nombre) + 1);
enviar_paquete(p, socketPlan);
eliminar_paquete(p);
 
    devolver_bloqueado(socketPlan, regs, jid);
    return SYSCALL_JOB_DEVUELTO;
}
 
t_resultado_syscall syscall_exit(int socketPlan, t_registros_core* regs, uint32_t jid, t_log* logger) {
    log_info(logger, "## JID: %u - Ejecutando: EXIT", jid);
 
    t_paquete* p = crear_paquete(SYSCALL_EXIT);
    agregar_a_paquete(p, &jid, sizeof(uint32_t));
    enviar_paquete(p, socketPlan);
    eliminar_paquete(p);
 
    // EXIT no incrementa el pc: el Job termina
    devolver_job(socketPlan, regs, jid, MOTIVO_EXIT_JOB);
    return SYSCALL_JOB_DEVUELTO;
}