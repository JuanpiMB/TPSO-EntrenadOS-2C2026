#include "consola.h"

static int hex_a_bytes(const char* hex_str, uint8_t* buffer, int max_bytes) {
    int len = strlen(hex_str);
    int cant_bytes = len / 2;
    if (cant_bytes > max_bytes) cant_bytes = max_bytes;
    for (int i = 0; i < cant_bytes; i++) {
        sscanf(hex_str + 2 * i, "%02hhx", &buffer[i]);
    }
    return cant_bytes;
}

// 1. Comando INFO: Muestra contenido del Superbloque
static void comando_info(void) {
    pthread_mutex_lock(&fs->mutex_fs);
    t_superbloque* sb = get_superbloque();

    t_directorio_entry* dir = get_tabla_directorio();
    uint32_t max_entradas = cant_max_entradas_directorio();
    int archivos_encontrados = 0;
    for (uint32_t i = 0; i < max_entradas; i++) {
        if (dir[i].estado == 1) archivos_encontrados++;
    }

    printf("\n=== INFORMACION DEL SUPERBLOQUE ===\n");
    printf("Firma (Magic):             %.*s\n", FS_MAGIC_LEN, sb->magic_number);
    printf("Tamaño de Bloque:          %u bytes\n", sb->tam_bloque);
    printf("Cantidad de Bloques:       %u\n", sb->cant_bloques);
    printf("Bloques Directorio:        %u\n", sb->bloques_directorio);
    printf("Entradas Directorio:       %d ocupadas / %u totales\n", archivos_encontrados, max_entradas);
    printf("Bloques FAT:               %u\n", fs->bloques_fat);
    printf("Bloque Inicio Datos:       %u\n", fs->bloque_inicio_datos);
    printf("Bloques Datos Libres:      %u / %u\n", fat_contar_bloques_libres(), fs->cant_bloques_datos);
    printf("Rango de FAT:              %u hasta %u\n", fs->bloque_inicio_fat, (fs->bloque_inicio_directorio - 1));
    printf("Rango de Directorio:       %u hasta %u\n", fs->bloque_inicio_directorio, (fs->bloque_inicio_datos - 1));
    printf("Rango de Datos:            %u hasta %u\n", fs->bloque_inicio_datos, (sb->cant_bloques - 1));
    printf("Tamaño total del volumen:  %zu bytes\n", fs->tamanio_total);
    printf("===================================\n\n");
    pthread_mutex_unlock(&fs->mutex_fs);
}

// 2. Comando LS: Lista archivos del directorio
static void comando_ls(void) {
    pthread_mutex_lock(&fs->mutex_fs);
    t_directorio_entry* dir = get_tabla_directorio();
    uint32_t max_entradas = cant_max_entradas_directorio();
    int archivos_encontrados = 0;
    printf("\n%-4s | %-24s | %-12s | %-14s\n", "IDX", "NOMBRE", "TAMAÑO (B)", "PRIMER BLOQUE");
    printf("-----+--------------------------+--------------+---------------\n");
    for (uint32_t i = 0; i < max_entradas; i++) {
        if (dir[i].estado == 1) {
            printf("%-4u | %-24s | %-12u | 0x%08X\n", i, dir[i].nombre, dir[i].tamanio, dir[i].primer_bloque);
            archivos_encontrados++;
        }
    }
    if (archivos_encontrados == 0) {
        printf(" (Directorio vacío)\n");
    }
    printf("Total de archivos: %d\n\n", archivos_encontrados);
    pthread_mutex_unlock(&fs->mutex_fs);
}

// 3. Comando CAT <CheckpointName> <cantBytes>: Muestra en hexadecimal
static void comando_cat(char* nombre, int cant_bytes) {
    pthread_mutex_lock(&fs->mutex_fs);
    t_directorio_entry* dir = get_tabla_directorio();
    uint32_t max_entradas = cant_max_entradas_directorio();
    int idx = -1;
    for (uint32_t i = 0; i < max_entradas; i++) {
        if (dir[i].estado == 1 && strcmp(dir[i].nombre, nombre) == 0) {
            idx = i;
            break;
        }
    }
    if (idx == -1) {
        printf("Error: Archivo '%s' no encontrado.\n", nombre);
        pthread_mutex_unlock(&fs->mutex_fs);
        return;
    }
    // Leemos la cadena de bloques
    t_list* bloques = fat_obtener_cadena(dir[idx].primer_bloque);
    int bytes_a_leer = cant_bytes;
    if (bytes_a_leer > dir[idx].tamanio) bytes_a_leer = dir[idx].tamanio;
    printf("\nContenido de '%s' (%d bytes):\n", nombre, bytes_a_leer);
    int bytes_leidos = 0;
    char buffer_bloque[configSTOR->tam_bloque];
    for (int i = 0; i < list_size(bloques) && bytes_leidos < bytes_a_leer; i++) {
        uint32_t* nro_bloque = list_get(bloques, i);
        leer_bloque(*nro_bloque, buffer_bloque);
        int por_leer_en_este_bloque = configSTOR->tam_bloque;
        if (bytes_leidos + por_leer_en_este_bloque > bytes_a_leer) {
            por_leer_en_este_bloque = bytes_a_leer - bytes_leidos;
        }
        for (int b = 0; b < por_leer_en_este_bloque; b++) {
            printf("%02X ", (uint8_t)buffer_bloque[b]);
            bytes_leidos++;
        }
    }
    printf("\n\n");
    list_destroy_and_destroy_elements(bloques, free);
    pthread_mutex_unlock(&fs->mutex_fs);
}

// 4. Comando RM <CheckpointName>: Borra un archivo
static void comando_rm(char* nombre) {
    t_resp_operacion resultado = eliminar_checkpoint(nombre);
    if (resultado == OP_EXITO) {
        printf("Archivo '%s' eliminado correctamente.\n", nombre);
    } else if (resultado == OP_ERROR_NO_EXISTE) {
        printf("Error: Archivo '%s' no encontrado para eliminar.\n", nombre);
    } else {
        printf("Error: no se pudo eliminar '%s' (ver log).\n", nombre);
    }
}

// 5. Comando WRITE <CheckpointName> <hexaContent>: Crea o escribe hasta 20 bytes
static void comando_write(char* nombre, char* hexa_content) {
    uint8_t datos[20];
    int tamanio = hex_a_bytes(hexa_content, datos, 20);

    t_resp_operacion resultado = guardar_checkpoint(nombre, datos, tamanio);
    if (resultado == OP_EXITO) {
        printf("Archivo '%s' guardado exitosamente (%d bytes).\n", nombre, tamanio);
    } else {
        printf("Error: no se pudo guardar '%s' (ver log).\n", nombre);
    }
}

void* iniciar_consola(void* arg) {
    (void)arg;
    rl_catch_signals = 0; // Permite que SIGINT (Ctrl+C) llegue al handler del proceso

    char* linea;
    while ((linea = readline("STORAGE> ")) != NULL) {
        if (strlen(linea) > 0) {
            add_history(linea);
            char comando[64], arg1[64], arg2[64];
            int partes = sscanf(linea, "%s %s %s", comando, arg1, arg2);
            if (strcasecmp(comando, "INFO") == 0) {
                comando_info();
            } else if (strcasecmp(comando, "LS") == 0) {
                comando_ls();
            } else if (strcasecmp(comando, "CAT") == 0 && partes >= 3) {
                comando_cat(arg1, atoi(arg2));
            } else if (strcasecmp(comando, "WRITE") == 0 && partes >= 3) {
                comando_write(arg1, arg2);
            } else if (strcasecmp(comando, "RM") == 0 && partes >= 2) {
                comando_rm(arg1);
            } else if (strcasecmp(comando, "EXIT") == 0) {
                free(linea);
                raise(SIGINT); // destraba el accept() del hilo principal para poder cerrar y que no queden bloques still reachable (memory leaks)
                break;
            } else {
                printf("Comando no reconocido. Comandos válidos: INFO, LS, CAT <archivo> <cant>, WRITE <archivo> <hex>, RM <archivo>, EXIT\n");
            }
        }
        free(linea);
    }
    return NULL;
}