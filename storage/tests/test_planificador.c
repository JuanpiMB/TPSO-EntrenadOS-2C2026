#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <utils/conexiones.h>
#include <utils/paquete.h>

// Función auxiliar para leer el código y vaciar el buffer que acompaña al paquete
int recibir_respuesta_codigo(int socket) {
    int cod = recibir_operacion(socket);
    int size;
    void* buffer = recibir_buffer(&size, socket);
    free(buffer);
    return cod;
}

int main(int argc, char* argv[]) {
    printf("--- SIMULADOR DE PLANIFICADOR ---\n");

    // 1. Conectar a Storage en el puerto 8082
    int socket_storage = crearConexionCliente("127.0.0.1", "8082");
    if (socket_storage < 0) {
        printf("Error al conectar con Storage. ¿Está corriendo el servidor?\n");
        return 1;
    }
    printf("1. Conectado a Storage exitosamente.\n");

    // 2. Handshake
    t_paquete* p_handshake = crear_paquete(HANDSHAKE_PLANIFICADOR);
    enviar_paquete(p_handshake, socket_storage);
    eliminar_paquete(p_handshake);
    int cod_resp = recibir_respuesta_codigo(socket_storage);
    if (cod_resp == HANDSHAKE_OK) {
        printf("2. Handshake OK recibido de Storage.\n");
    } else {
        printf("Error en Handshake: código %d\n", cod_resp);
        liberar_conexion(socket_storage);
        return 1;
    }

    // 3. Probar GUARDAR CHECKPOINT
    char* nombre_cp = "modelo_ia_v1";
    char* datos_a_guardar = "Este es un checkpoint de prueba con datos simulados del modelo de IA!";
    uint32_t tamanio = strlen(datos_a_guardar) + 1;
    t_paquete* p_guardar = crear_paquete(PLAN_STOR_GUARDAR_CHECKPOINT);
    agregar_a_paquete(p_guardar, nombre_cp, strlen(nombre_cp) + 1);
    agregar_a_paquete(p_guardar, &tamanio, sizeof(uint32_t));
    agregar_a_paquete(p_guardar, datos_a_guardar, tamanio);
    enviar_paquete(p_guardar, socket_storage);
    eliminar_paquete(p_guardar);
    cod_resp = recibir_respuesta_codigo(socket_storage);
    if (cod_resp == STOR_PLAN_RESPUESTA_OK) {
        printf("3. Checkpoint '%s' GUARDADO con éxito en Storage!\n", nombre_cp);
    } else {
        printf("Error al guardar checkpoint: código %d\n", cod_resp);
    }

    // 4. Probar CARGAR CHECKPOINT
    t_paquete* p_cargar = crear_paquete(PLAN_STOR_CARGAR_CHECKPOINT);
    agregar_a_paquete(p_cargar, nombre_cp, strlen(nombre_cp) + 1);
    enviar_paquete(p_cargar, socket_storage);
    eliminar_paquete(p_cargar);
    cod_resp = recibir_operacion(socket_storage);
    if (cod_resp == STOR_PLAN_RESPUESTA_DATOS) {
        t_list* valores = recibir_paquete(socket_storage);
        uint32_t tam_recibido = *((uint32_t*)list_get(valores, 0));
        char* datos_recibidos = (char*)list_get(valores, 1);
        printf("4. Checkpoint CARGADO con éxito (%u bytes)!\n", tam_recibido);
        printf("   Contenido recuperado: \"%s\"\n", datos_recibidos);
        list_destroy_and_destroy_elements(valores, free);
    } else {
        printf("Error al cargar checkpoint: código %d\n", cod_resp);
    }
    
    // 5. Probar ELIMINAR CHECKPOINT
    t_paquete* p_eliminar = crear_paquete(PLAN_STOR_ELIMINAR_CHECKPOINT);
    agregar_a_paquete(p_eliminar, nombre_cp, strlen(nombre_cp) + 1);
    enviar_paquete(p_eliminar, socket_storage);
    eliminar_paquete(p_eliminar);
    cod_resp = recibir_respuesta_codigo(socket_storage);
    if (cod_resp == STOR_PLAN_RESPUESTA_OK) {
        printf("5. Checkpoint '%s' ELIMINADO con éxito!\n", nombre_cp);
    } else {
        printf("Error al eliminar checkpoint: código %d\n", cod_resp);
    }

    liberar_conexion(socket_storage);
    printf("--- FIN DE PRUEBAS EXITOSO ---\n");
    return 0;
}