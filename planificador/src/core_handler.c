/*
#include "planificador.h"
#include "main.h"
#include "core_handler.h"

void* antender_cliente (void* arg){
    
    int sock = *((int*)arg);
    free(arg); 

    int op = recibir_operacion(sock);
    if(op == -1) return NULL;
    t_list* args = recibir_paquete(sock);


    switch (op){
        case HANDSHAKE_CORE: {
            t_core* core = malloc(sizeof(t_core));
            core->id = strdup((char*) list_get(args, 0));
            core->socket = sock;
            core->ocupado
        }
    }

}
*/