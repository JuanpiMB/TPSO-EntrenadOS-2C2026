#include "ciclo.h"
#include "instrucciones.h"
#include "mmu.h"
#include <utils/paquete.h>
#include <commons/string.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
 
extern t_log* loggerCORE;
 
// serializa y devuelve el contexto al plani
void devolver_job(int socketPlan, t_registros_core* regs, uint32_t jid, int motivo) {
t_paquete* p = crear_paquete(CORE_PLAN_DEVOLVER_JOB);
 
 agregar_a_paquete(p, &jid, sizeof(uint32_t));
 agregar_a_paquete(p, &motivo, sizeof(int));
 
    // contexto de registros
agregar_a_paquete(p, &regs->PC, sizeof(uint32_t));
agregar_a_paquete(p, &regs->P0, sizeof(uint32_t));

    agregar_a_paquete(p, &regs->P1, sizeof(uint32_t));
    agregar_a_paquete(p, &regs->P2, sizeof(uint32_t));
    agregar_a_paquete(p, &regs->P3, sizeof(uint32_t));
    agregar_a_paquete(p, &regs->P4, sizeof(uint32_t));
    agregar_a_paquete(p, &regs->P5, sizeof(uint32_t));
    agregar_a_paquete(p, &regs->AX, sizeof(uint32_t));
    agregar_a_paquete(p, &regs->BX, sizeof(uint32_t));
    agregar_a_paquete(p, &regs->CX, sizeof(uint32_t));
    agregar_a_paquete(p, &regs->DX, sizeof(uint32_t));
    agregar_a_paquete(p, &regs->E1, sizeof(uint32_t));
    agregar_a_paquete(p, &regs->E2, sizeof(uint32_t));
    agregar_a_paquete(p, &regs->E3, sizeof(uint32_t));
 
    enviar_paquete(p, socketPlan);
    eliminar_paquete(p);
}
 
static void devolver_job_page_fault(int socketPlan, int socketPlaca, t_registros_core* regs, uint32_t jid, uint32_t nro_pagina) {
log_info(loggerCORE, "## JID: %u - Page Fault - Página: %u", jid, nro_pagina);

// Deslockear todas las paginas del job en la placa antes de devolverlo al planificador
mmu_deslock(socketPlaca, jid);

t_paquete* p = crear_paquete(CORE_PLAN_DEVOLVER_JOB);
agregar_a_paquete(p, &jid, sizeof(uint32_t));
int motivo = MOTIVO_PAGE_FAULT;
agregar_a_paquete(p, &motivo, sizeof(int));
agregar_a_paquete(p, &nro_pagina, sizeof(uint32_t));

agregar_a_paquete(p, &regs->PC, sizeof(uint32_t));
agregar_a_paquete(p, &regs->P0, sizeof(uint32_t));
agregar_a_paquete(p, &regs->P1, sizeof(uint32_t));
agregar_a_paquete(p, &regs->P2, sizeof(uint32_t));
agregar_a_paquete(p, &regs->P3, sizeof(uint32_t));
agregar_a_paquete(p, &regs->P4, sizeof(uint32_t));
agregar_a_paquete(p, &regs->P5, sizeof(uint32_t));
agregar_a_paquete(p, &regs->AX, sizeof(uint32_t));
agregar_a_paquete(p, &regs->BX, sizeof(uint32_t));
agregar_a_paquete(p, &regs->CX, sizeof(uint32_t));
agregar_a_paquete(p, &regs->DX, sizeof(uint32_t));
agregar_a_paquete(p, &regs->E1, sizeof(uint32_t));
agregar_a_paquete(p, &regs->E2, sizeof(uint32_t));
agregar_a_paquete(p, &regs->E3, sizeof(uint32_t));
enviar_paquete(p, socketPlan);
eliminar_paquete(p);
}

void cargar_contexto(t_registros_core* regs, void* buf, int* desp) {
*desp += sizeof(int); memcpy(&regs->PC, buf + *desp, sizeof(uint32_t)); *desp += sizeof(uint32_t);
 *desp += sizeof(int); memcpy(&regs->P0, buf + *desp, sizeof(uint32_t)); *desp += sizeof(uint32_t);
 *desp += sizeof(int); memcpy(&regs->P1, buf + *desp, sizeof(uint32_t)); *desp += sizeof(uint32_t);
 *desp += sizeof(int); memcpy(&regs->P2, buf + *desp, sizeof(uint32_t)); *desp += sizeof(uint32_t);
  *desp += sizeof(int); memcpy(&regs->P3, buf + *desp, sizeof(uint32_t)); *desp += sizeof(uint32_t);
 *desp += sizeof(int); memcpy(&regs->P4, buf + *desp, sizeof(uint32_t)); *desp += sizeof(uint32_t);
    *desp += sizeof(int); memcpy(&regs->P5, buf + *desp, sizeof(uint32_t)); *desp += sizeof(uint32_t);
    *desp += sizeof(int); memcpy(&regs->AX, buf + *desp, sizeof(uint32_t)); *desp += sizeof(uint32_t);
    *desp += sizeof(int); memcpy(&regs->BX, buf + *desp, sizeof(uint32_t)); *desp += sizeof(uint32_t);
    *desp += sizeof(int); memcpy(&regs->CX, buf + *desp, sizeof(uint32_t)); *desp += sizeof(uint32_t);
    *desp += sizeof(int); memcpy(&regs->DX, buf + *desp, sizeof(uint32_t)); *desp += sizeof(uint32_t);
    *desp += sizeof(int); memcpy(&regs->E1, buf + *desp, sizeof(uint32_t)); *desp += sizeof(uint32_t);
    *desp += sizeof(int); memcpy(&regs->E2, buf + *desp, sizeof(uint32_t)); *desp += sizeof(uint32_t);

    *desp += sizeof(int); memcpy(&regs->E3, buf + *desp, sizeof(uint32_t)); *desp += sizeof(uint32_t);
} // aca para cada registro saltea el campo de tamñao y copia el valor y avanza el desp
 
// check interrupt, no es bloqueante
static bool hay_interrupcion(int socketPlan) {
    int cod_op;

    ssize_t bytes = recv(socketPlan, &cod_op, sizeof(int), MSG_DONTWAIT);
    if (bytes > 0 && cod_op == PLAN_CORE_INTERRUPCION) {
    int size;
    void* buf = recibir_buffer(&size, socketPlan);
    free(buf);
    return true;
    }
    return false;
}
 
// fetch (pide instrucción a la placa)
static char* fetch(int socketPlaca, uint32_t jid, uint32_t pc, t_log* logger) {
 t_paquete* p = crear_paquete(CORE_PLACA_FETCH);
    agregar_a_paquete(p, &jid, sizeof(uint32_t));
    agregar_a_paquete(p, &pc, sizeof(uint32_t));
    enviar_paquete(p, socketPlaca);
     eliminar_paquete(p);
 
    log_info(logger, "## JID: %u - FETCH - Program Counter: %u", jid, pc);
 
    int op = recibir_operacion(socketPlaca);
    if (op == PLACA_CORE_INSTRUCCION) {
     int size;
      void* buf = recibir_buffer(&size, socketPlaca);
int desp = sizeof(int);
        char* instruccion = strdup((char*)(buf + desp));
        free(buf);
        return instruccion;
    }
    return NULL;
}
 
// ciclo de job: fetch-decode-execute-check-interrupt
static void ejecutar_ciclo(int socketPlan, int socketPlaca, t_registros_core* regs, uint32_t jid, t_log* logger) {
    bool terminar = false;
 
    while (!terminar) {
   // fetch
    char* instruccion = fetch(socketPlaca, jid, regs->PC, logger);
        if (!instruccion) {
         log_error(logger, "No se pudo obtener instrucción del JID %u PC %u", jid, regs->PC);
         mmu_deslock(socketPlaca, jid);
         devolver_job(socketPlan, regs, jid, MOTIVO_EXIT_JOB);
        return;
        }
 
        // decode
        char** args = string_split(instruccion, " ");
        char* op = args[0];
        bool modifico_pc = false;
        bool page_fault = false;
        bool es_syscall_mem = false;
     uint32_t nro_pagina_fault = 0;

        // execute
     if(strcmp(op, "NOOP") == 0){
         ejecutar_NOOP(regs, jid, logger);
    }
        else if (strcmp(op, "SET") == 0){
        ejecutar_SET(regs, args[1], args[2], jid, logger);

 } else if (strcmp(op, "SUM") == 0){
        ejecutar_SUM(regs, args[1], args[2], jid, logger);

} else if (strcmp(op, "SUB") == 0){
        ejecutar_SUB(regs, args[1], args[2], jid, logger);

 }  
  else if (strcmp(op, "JNZ") == 0) {
         modifico_pc = ejecutar_JNZ(regs, args[1], args[2], jid, logger);

     }else if (strcmp(op, "FORWARD") == 0) {
            if (!ejecutar_FORWARD(socketPlaca, regs, args[1], args[2], args[3], args[4], jid, &nro_pagina_fault, logger))
             page_fault = true;
    
    } else if (strcmp(op, "BACKWARD") == 0) {
            if (!ejecutar_BACKWARD(socketPlaca, regs, args[1], args[2], args[3], args[4], jid, &nro_pagina_fault, logger))
            page_fault = true;
    
    } else if (strcmp(op, "UPDATE") == 0) {
            if (!ejecutar_UPDATE(socketPlaca, regs, args[1], args[2], args[3], jid, &nro_pagina_fault, logger))
            page_fault = true;

     } else if (strcmp(op, "INIT_JOB") == 0) {
            syscall_init_job(socketPlan, regs, args[1], jid, logger);
 
      } else if(strcmp(op, "EXIT") == 0) {
            log_info(logger, "## JID: %u - Ejecutando: EXIT", jid);
            mmu_deslock(socketPlaca, jid);
            devolver_job(socketPlan, regs, jid, MOTIVO_EXIT_JOB);
            terminar = true;
 
        } else {
            log_info(logger, "## JID: %u - Ejecutando: %s (pendiente memoria)", jid, op);
            es_syscall_mem = true;
        }
 
    if (page_fault) {
         devolver_job_page_fault(socketPlan, socketPlaca, regs, jid, nro_pagina_fault);
        terminar = true;

    } else if (!terminar) {
        //incrementar PC si no fue modificado
        if (!modifico_pc)
            regs->PC++;


    if (!es_syscall_mem)
         mmu_deslock(socketPlaca, jid);
 
        // check interrupt
        if(hay_interrupcion(socketPlan)) {
            log_info(logger, "## Interrupción recibida");
            mmu_deslock(socketPlaca, jid);
            devolver_job(socketPlan, regs, jid, MOTIVO_FIN_QUANTUM);
        terminar = true;
        }
        string_array_destroy(args);
        free(instruccion);
    }
}
 
// loop principal
void iniciar_ejecucion(int socketPlan, int socketPlaca, t_log* logger){
    while (1) {
        // esperar JID + contexto del plani
    int op = recibir_operacion(socketPlan);
     if(op != PLAN_CORE_ENVIAR_JOB){
        log_warning(logger, "Op inesperada del Planificador: %d", op);
        continue;
    }
     int size;
     void* buf = recibir_buffer(&size, socketPlan);
    int desp = 0;
 
    //leer JID
    desp += sizeof(int);
     uint32_t jid;
     memcpy(&jid, buf + desp, sizeof(uint32_t));
    desp += sizeof(uint32_t);
    
     //cargamos contexto
    t_registros_core regs;
    cargar_contexto(&regs, buf, &desp);
     free(buf);

     log_info(logger, "## JID: %u recibido — PC: %u", jid, regs.PC);
 
     ejecutar_ciclo(socketPlan, socketPlaca, &regs, jid, logger);
    }
}