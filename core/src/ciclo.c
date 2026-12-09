#include "ciclo.h"
#include "instrucciones.h"
#include "syscalls.h"
#include "mmu.h"
#include <utils/paquete.h>
#include <commons/string.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <poll.h>
#include <errno.h>
 
extern t_log* loggerCORE;

static void limpiar_interrupciones_pendientes(int socketInt){
    struct pollfd evento = { .fd = socketInt, .events = POLLIN};
    while(poll(&evento, 1, 0) > 0 && (evento.revents & POLLIN)){
        int op = recibir_operacion(socketInt);
        if(op == -1) break;
        int size;
        void* buf = recibir_buffer(&size, socketInt);
        free(buf);
    }
}
 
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
int motivo = MOTIVO_PAGE_FAULT;
agregar_a_paquete(p, &jid, sizeof(uint32_t));
agregar_a_paquete(p, &motivo, sizeof(int));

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
agregar_a_paquete(p, &nro_pagina, sizeof(uint32_t)); // NAHUE: CAMBIO DE POSICION EN NRO DE PAGINA PARA QUE PLANI LO PUEDA LEER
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
static bool hay_interrupcion(int socketInt, uint32_t jid) {
    struct pollfd evento = {.fd = socketInt, .events = POLLIN};
    int resultado;
    do {
        resultado = poll(&evento, 1, 0);
    } while (resultado == -1 && errno == EINTR);

    if (resultado == -1) {
        log_error(loggerCORE, "Error al consultar el socket de interrupciones: %s", strerror(errno));
        return false;
    }
    if (resultado == 0) return false;
    if (evento.revents & (POLLERR | POLLHUP | POLLNVAL)) {
        log_error(loggerCORE, "Se perdió la conexión del socket de interrupciones");
        return false;
    }
    if (!(evento.revents & POLLIN)) return false;

    int cod_op = recibir_operacion(socketInt);
    if (cod_op == -1) {
        log_error(loggerCORE, "Se cerró el socket de interrupciones");
        return false;
    }

    int size;
    void* buf = recibir_buffer(&size, socketInt);
    bool interrumpir = false;
    if (cod_op == PLAN_CORE_INTERRUPCION &&
        size >= (int)(sizeof(int) + sizeof(uint32_t))) {
        uint32_t jid_interrumpido;
        memcpy(&jid_interrumpido, buf + sizeof(int), sizeof(jid_interrumpido));
        interrumpir = jid_interrumpido == jid;
    } else {
        log_warning(loggerCORE, "Mensaje inesperado en el socket de interrupciones: op %d", cod_op);
    }
    free(buf);
    return interrumpir;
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
static void ejecutar_ciclo(int socketPlan, int socketPlaca, int socketInt, t_registros_core* regs, uint32_t jid, t_log* logger) {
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
        string_trim(&instruccion);
        char** args = string_split(instruccion, " ");
        char* op = args[0];
        bool modifico_pc = false;
        bool page_fault = false;
        uint32_t nro_pagina_fault = 0;
        t_resultado_syscall res = SYSCALL_CONTINUA;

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
        res = syscall_init_job(socketPlan, args[1], jid, logger);

        } else if (strcmp(op, "ALLOC") == 0) {
        res = syscall_alloc(socketPlan, regs, args[1], args[2], jid, logger);
 
        } else if (strcmp(op, "FREE") == 0) {
         res = syscall_free(socketPlan, regs, args[1], jid, logger);
 
        } else if (strcmp(op, "LOAD_BATCH") == 0) {
            res = syscall_load_batch(socketPlan, socketPlaca, regs, args[1], args[2], args[3], jid, &nro_pagina_fault, logger);
 
        } else if (strcmp(op, "LABEL") == 0) {
            res = syscall_label(socketPlan, socketPlaca, regs, args[1], args[2], jid, &nro_pagina_fault, logger);
 
        } else if (strcmp(op, "REPORT") == 0) {
            res = syscall_report(socketPlan, socketPlaca, regs, args[1], args[2], jid, &nro_pagina_fault, logger);
 
        } else if (strcmp(op, "SAVE_CHECKPOINT") == 0) {
            res = syscall_save_checkpoint(socketPlan, socketPlaca, regs, args[1], args[2], args[3], jid, &nro_pagina_fault, logger);
 
        } else if (strcmp(op, "LOAD_CHECKPOINT") == 0) {
        res = syscall_load_checkpoint(socketPlan, socketPlaca, regs, args[1], args[2], args[3], jid, &nro_pagina_fault, logger);
 
        //syscalls bloqueantes, sin memoria, no pueden generar page fault
        } else if (strcmp(op, "DELETE_CHECKPOINT") == 0) {
            res = syscall_delete_checkpoint(socketPlan, regs, args[1], jid, logger);
 
 
      } else if(strcmp(op, "EXIT") == 0) {
            mmu_deslock(socketPlaca, jid);
            res = syscall_exit(socketPlan, regs, jid, logger);
 
        } else {
        log_info(logger, "## JID: %u - Instruccion desconocida: %s", jid, op);
        mmu_deslock(socketPlaca, jid);
        devolver_job(socketPlan, regs, jid, MOTIVO_EXIT_JOB);
        terminar = true;
        }
 
    if (res == SYSCALL_PAGE_FAULT)
        page_fault = true;
    else if (res == SYSCALL_JOB_DEVUELTO || res == SYSCALL_JOB_FINALIZADO)
        terminar = true;

    if (page_fault) {
        devolver_job_page_fault(socketPlan, socketPlaca, regs, jid, nro_pagina_fault);
        terminar = true;

    } else if (!terminar) {
        //incrementar PC si no fue modificado
        if (!modifico_pc)
            regs->PC++;

     mmu_deslock(socketPlaca, jid);
 
        // check interrupt
        if(hay_interrupcion(socketInt, jid)) {
            log_info(logger, "## Interrupción recibida");
            //mmu_deslock(socketPlaca, jid); Ya lo hace afuera del if, no es necesario repetirlo
            devolver_job(socketPlan, regs, jid, MOTIVO_FIN_QUANTUM);
        terminar = true;
        } 
    }
    string_array_destroy(args);
     free(instruccion);
    }
}
// loop principal
void iniciar_ejecucion(int socketPlan, int socketPlaca, int socketInt, t_log* logger){
    while (1) {
        // esperar JID + contexto del plani
    int op = recibir_operacion(socketPlan);
     if(op == -1) {
        log_error(logger, "Se perdió la conexión con el Planificador");
        return;
    }

     int size;
     void* buf = recibir_buffer(&size, socketPlan);
    
     if (op != PLAN_CORE_ENVIAR_JOB) {
        log_debug(logger, "Se recibió una operación inesperada del Planificador: %d", op);
        free(buf);
        continue;
    }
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

     limpiar_interrupciones_pendientes(socketInt); // funcion aux que esta en caso de que justo un job termine su q casi al mismo tiempo que sale por un PF o BLOQ, entonces
                                                    // el paquete que se mando para interrumpir quedo en el buffer, si llega a volver a ejecutar ese mismo job, por el JID
                                                    // lo va a desalojar en la primera instruccion porque le quedo esa interrupcion vieja.
     ejecutar_ciclo(socketPlan, socketPlaca, socketInt, &regs, jid, logger);
    }
}
