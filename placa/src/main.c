#include "main.h"
#include <strings.h>
#include <signal.h>
#include <unistd.h>

static volatile sig_atomic_t finalizar = 0;
static int socketServidor = -1;

static void liberar_linea(void* arg) {
    free(*(char**)arg);
}

static void manejar_senal(int sig) {
    (void)sig;
    finalizar = 1;
    if (socketServidor != -1) {
        close(socketServidor);
        socketServidor = -1;
    }
}

void* atender_cliente(void* arg);
static void* consola(void* arg);
 
int main(int argc, char* argv[]) {
    if (argc < 2) {
        printf("Uso: %s <config>\n", argv[0]);
        return 1;
    }
 
    // 1. Config y logger
    iniciar_config(argv[1]);
    log_info(loggerPLACA, "## Placa iniciando...");


    // 2. Iniciar RAM    
    inicializar_memoria(configPLACA->tam_memoria, configPLACA->tam_pagina);
    
    inicializar_offload(configPLACA->path_offload, configPLACA->tam_offload, configPLACA->tam_pagina, configPLACA->retardo_offload);
    inicializar_jobs();

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = manejar_senal;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0; // Sin SA_RESTART para que accept() salga con EINTR
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);


    // 3. Levantar servidor (atiende Planificador y Cores)
    socketServidor = crearConexionServidor(configPLACA->puerto_escucha);
    log_info(loggerPLACA, "## Servidor escuchando en puerto %s", configPLACA->puerto_escucha);


    pthread_t hilo_consola;
    pthread_create(&hilo_consola, NULL, consola, NULL);

    // 4. Aceptar conexiones
    while (!finalizar) {
        
        int cliente = esperarCliente(socketServidor);
        if(cliente<0){
            if(finalizar) break;
            continue;
        }
        
        int* clientePtr = malloc(sizeof(int));        
        *clientePtr = cliente;
 
        pthread_t hilo;
        pthread_create(&hilo, NULL, atender_cliente, clientePtr);
        pthread_detach(hilo);
    }

    pthread_cancel(hilo_consola);
    pthread_join(hilo_consola, NULL);
 
    destruir_jobs();
    destruir_memoria();
    destruir_offload();
    liberar_config();
    return 0;
}


static void responder(int socket, t_paquete* r) {
    usleep(configPLACA->retardo_memoria * 1000);   // SLEPP MEMORIA
    enviar_paquete(r, socket);
    eliminar_paquete(r);
}



void* atender_cliente(void* arg) {
    int socket_cliente = *((int*)arg);
    free(arg);
    

    while (1) {
        op_code cod = recibir_operacion(socket_cliente);
        if (cod == -1) {
            // El cliente se desconectó
            log_info(loggerPLACA, "Cliente desconectado del socket %d", socket_cliente);
            break;
        }
        
        t_list* valores = NULL;
        t_paquete* resp = NULL;
        uint32_t jid = 0;
 
        switch (cod) {
            case HANDSHAKE_PLANIFICADOR:{
                valores = recibir_paquete(socket_cliente);
                list_destroy_and_destroy_elements(valores, free); 
                
                resp = crear_paquete(HANDSHAKE_OK);
                enviar_paquete(resp, socket_cliente);
                eliminar_paquete(resp);
                log_info(loggerPLACA, "## Módulo: Planificador");
                break;
            }
            case HANDSHAKE_CORE:{
                valores = recibir_paquete(socket_cliente);
                list_destroy_and_destroy_elements(valores, free);
                resp = crear_paquete(HANDSHAKE_OK);
                agregar_a_paquete(resp, &(configPLACA->tam_pagina), sizeof(int));
                enviar_paquete(resp, socket_cliente);
                eliminar_paquete(resp);
                log_info(loggerPLACA, "## Módulo: Core");
                log_debug(loggerPLACA, "Tam Pagina enviado: %d", configPLACA->tam_pagina);
                break;
            }
            case PLAN_PLACA_CREAR_JOB:{
                valores = recibir_paquete(socket_cliente);
                
                jid = *(uint32_t*) list_get(valores, 0);
                char* path = (char*) list_get(valores, 1);
                
                int32_t jidref = crear_job(jid,path);
                
                list_destroy_and_destroy_elements(valores, free);

                if(jidref >= 0){
                    log_info(loggerPLACA, "## JID: %d - Job Creado",jidref);
                    resp = crear_paquete(PLACA_PLAN_RESPUESTA_OK);
                }
                else{
                    log_warning(loggerPLACA, "No se pudo crear job %d", jid);
                    resp = crear_paquete(PLACA_PLAN_ERROR);
                }
                
                responder(socket_cliente, resp);              
                break;
            }
            case PLAN_PLACA_FINALIZAR_JOB:{
                valores = recibir_paquete(socket_cliente);
                jid = *(uint32_t*) list_get(valores, 0);
                list_destroy_and_destroy_elements(valores, free);

                finalizar_job(jid);
                responder(socket_cliente, crear_paquete(PLACA_PLAN_RESPUESTA_OK));
                break;
            }
            case CORE_PLACA_FETCH:{
                valores = recibir_paquete(socket_cliente);
                jid = *(uint32_t*) list_get(valores, 0);
                uint32_t pc  = *(uint32_t*) list_get(valores, 1);
                list_destroy_and_destroy_elements(valores, free);

                char* instr = obtener_instruccion(jid, pc);

                if (instr != NULL) {
                    log_info(loggerPLACA, "## JID: %u - Obtener instrucción: %u - Instrucción: %s", jid, pc, instr);

                    resp = crear_paquete(PLACA_CORE_INSTRUCCION);
                    agregar_a_paquete(resp, instr, strlen(instr) + 1);
                    free(instr);
                } else {
                    resp = crear_paquete(PLACA_CORE_ERROR);
                }
                responder(socket_cliente, resp);
                break;
            }            
            case PLAN_PLACA_ASIGNAR_ESPACIO:{                
                valores = recibir_paquete(socket_cliente);                
                jid = *(uint32_t*) list_get(valores, 0);
                uint32_t tamanio = *(uint32_t*) list_get(valores, 1);                
                list_destroy_and_destroy_elements(valores, free);

                int32_t dir_logica = asignar_espacio(jid, tamanio);
                
                if (dir_logica >= 0) {
                    resp = crear_paquete(PLACA_PLAN_RESPUESTA_DATOS);
                    agregar_a_paquete(resp, &dir_logica, sizeof(int32_t));
                    log_info(loggerPLACA, "## JID: %u - Asignación - Dirección Lógica: %u - Tamaño: %u", jid, dir_logica, tamanio);
                } else {
                    resp = crear_paquete(PLACA_PLAN_SIN_ESPACIO);  //SE SUPONE QUE FALLA SOLO SI NO HAY ESPACIO EN OFLOAD
                }
                responder(socket_cliente,resp);
                break;   
            }     

              case PLAN_PLACA_LIBERAR_ESPACIO:{
                valores = recibir_paquete(socket_cliente);                
                jid = *(uint32_t*) list_get(valores, 0);
                uint32_t dir_logica = *(uint32_t*) list_get(valores, 1);                
                list_destroy_and_destroy_elements(valores, free);
                if(liberar_espacio(jid, dir_logica)){
                    resp = crear_paquete(PLACA_PLAN_RESPUESTA_OK);    
                    
                }
                else{
                    resp = crear_paquete(PLACA_PLAN_ERROR);                    
                }
                responder(socket_cliente,resp);
                break;
            } 

            case PLAN_PLACA_CARGAR_PAGINA:{
                valores = recibir_paquete(socket_cliente);
                jid = *(uint32_t*) list_get(valores, 0);
                uint32_t pagina = *(uint32_t*) list_get(valores, 1);
                list_destroy_and_destroy_elements(valores, free);                  
                int32_t marco = cargar_pagina(jid, pagina);

                if(marco != -1){
                    log_info(loggerPLACA, "## JID: %u - Subida a Memoria - Página: %u - Marco: %d", jid, pagina, marco);
                    resp = crear_paquete(PLACA_PLAN_RESPUESTA_OK);
                    //agregar_a_paquete(resp, &marco, sizeof(int32_t));
                }
                else{
                    resp = crear_paquete(PLACA_PLAN_SIN_ESPACIO);  //FALLA SI NO HAY ESPACIO O SI EL JOB NO EXISTE
                    log_warning(loggerPLACA, "## JID: %u - No se pudo cargar pagina", jid);
                }
                responder(socket_cliente,resp);
                break;
            }
            case CORE_PLACA_OBTENER_MARCO:{ 
                valores = recibir_paquete(socket_cliente);
                jid    = *(uint32_t*) list_get(valores, 0);
                uint32_t pagina = *(uint32_t*) list_get(valores, 1);
                list_destroy_and_destroy_elements(valores, free);     
                int32_t marco = obtener_marco(jid, pagina);
                
                if (marco >= 0) {
                    resp = crear_paquete(PLACA_CORE_MARCO);
                    agregar_a_paquete(resp, &marco, sizeof(int32_t));
                } else {
                    resp= crear_paquete(PLACA_CORE_PAGE_FAULT);
                }
                responder(socket_cliente,resp);
                break;
            }          

            case CORE_PLACA_DESLOCK_PAGINAS:
            case PLAN_PLACA_DESLOCK_PAGINAS:{                
                valores = recibir_paquete(socket_cliente);
                if(valores == NULL || list_is_empty(valores)){
                    if(valores != NULL) list_destroy(valores);
                    break;
                }
                jid = *(uint32_t*) list_get(valores, 0);
                list_destroy_and_destroy_elements(valores, free);
                deslockear_paginas(jid);
                
                resp = crear_paquete(cod == PLAN_PLACA_DESLOCK_PAGINAS ? PLACA_PLAN_RESPUESTA_OK : PLACA_CORE_RESPUESTA_OK);
                responder(socket_cliente, resp);
                break;
            }

            case CORE_PLACA_LEER:
            case PLAN_PLACA_LEER: { // modifico esto porque si es que el leer_datos llega a fallar estamos agregando el buffer sin inicializar al paquete
                valores = recibir_paquete(socket_cliente);
                jid = *(uint32_t*) list_get(valores, 0);
                uint32_t dir = *(uint32_t*) list_get(valores, 1);
                uint32_t tam = *(uint32_t*) list_get(valores, 2);
                list_destroy_and_destroy_elements(valores, free);

                void* buffer = calloc(1, tam > 0 ? tam : 1);
                bool ok = leer_datos(jid, dir, tam, buffer);

                if(cod == PLAN_PLACA_LEER){
                    resp = crear_paquete(ok ? PLACA_PLAN_RESPUESTA_DATOS : PLACA_PLAN_ERROR);
                }
                else{
                    resp = crear_paquete(ok ? PLACA_CORE_DATOS : PLACA_CORE_ERROR);
                }
                if(ok){
                    agregar_a_paquete(resp, buffer, tam);
                }

                responder(socket_cliente,resp);
                free(buffer);
                break;
            }

            case CORE_PLACA_ESCRIBIR:
            case PLAN_PLACA_ESCRIBIR:{
                valores = recibir_paquete(socket_cliente);
                jid = *(uint32_t*) list_get(valores, 0);
                uint32_t dir = *(uint32_t*) list_get(valores, 1);
                uint32_t tam = *(uint32_t*) list_get(valores, 2);
                void* contenido = list_get(valores, 3);

                bool ok = escribir_datos(jid, dir, tam, contenido);
                list_destroy_and_destroy_elements(valores, free);

                if(cod == PLAN_PLACA_ESCRIBIR){
                    resp = crear_paquete(ok ? PLACA_PLAN_RESPUESTA_OK : PLACA_PLAN_ERROR);
                }
                else{
                    resp = crear_paquete(ok ? PLACA_CORE_ESCRITURA_OK : PLACA_CORE_ERROR);
                }

                responder(socket_cliente,resp);
                break;
            }

            default:
                log_warning(loggerPLACA, "Conexión desconocida - op: %d", cod);
                resp = crear_paquete(HANDSHAKE_ERROR);
                enviar_paquete(resp, socket_cliente);
                eliminar_paquete(resp);
                break;
        }
    }
    
    close(socket_cliente);
    return NULL;
}

static void* consola(void* arg) {
    (void)arg;
    char* linea = NULL;
    size_t cap = 0;
    pthread_cleanup_push(liberar_linea, &linea);
    while (getline(&linea, &cap, stdin) != -1) {
        linea[strcspn(linea, "\r\n")] = '\0';
        if (strcasecmp(linea, "INFO") == 0) {
            uint32_t libres = cantidad_marcos_libres();
            uint32_t totales = cantidad_marcos_totales();
            uint32_t lockeados = cantidad_marcos_lockeados();
            uint32_t off_ocup, off_tot;
            offload_info(&off_ocup, &off_tot);
            printf("Memoria ocupada: %.2f%%\n", 100.0 * (totales - libres) / totales);
            printf("Offload ocupado: %.2f%%\n", off_tot ? 100.0 * off_ocup / off_tot : 0.0);
            printf("Frames - Libres: %u | Lockeados: %u | Totales: %u\n", libres, lockeados, totales);
            printf("Jobs actuales: %u\n", cantidad_jobs());
        } else if (strcasecmp(linea, "TLS") == 0) {
            listar_jobs();
        } else if (linea[0] != '\0') {
            printf("Comando desconocido. Usar: INFO | TLS\n");
        }
    }
    pthread_cleanup_pop(1);
    return NULL;
}