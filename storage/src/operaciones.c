#include <operaciones.h>

t_resp_operacion guardar_checkpoint(const char* nombre, const void* datos, uint32_t tamanio) {
    log_info(loggerSTOR, "## Solicitud Guardar Checkpoint: %s", nombre);
    pthread_mutex_lock(&fs->mutex_fs);

    t_directorio_entry* dir = get_tabla_directorio();
    uint32_t max_entradas = cant_max_entradas_directorio();
    int idx_existente = -1;
    int idx_libre = -1;
    for (uint32_t i = 0; i < max_entradas; i++) {
        acceso_directorio(i);
        if (dir[i].estado == 1 && strcmp(dir[i].nombre, nombre) == 0) {
            idx_existente = i;
            break;
        }
        if (dir[i].estado == 0 && idx_libre == -1) {
            idx_libre = i;
        }
    }
    // Si ya existía, guardamos su cadena para liberarla después del COMMIT
    t_list* cadena_vieja = NULL;
    if (idx_existente != -1) {
        cadena_vieja = fat_obtener_cadena(dir[idx_existente].primer_bloque);
        idx_libre = idx_existente;
    } else {
        cadena_vieja = list_create();
    }

    // Validación de directorio lleno
    if (idx_libre == -1) {
        log_info(loggerSTOR, "## ERROR - Directorio lleno al intentar guardar: %s", nombre);
        pthread_mutex_unlock(&fs->mutex_fs);
        list_destroy_and_destroy_elements(cadena_vieja, free);
        return OP_ERROR_SIN_ESPACIO;
    }

    // Cálculo de bloques necesarios
    uint32_t bloques_necesarios = (tamanio + configSTOR->tam_bloque - 1) / configSTOR->tam_bloque;
    if (bloques_necesarios == 0) bloques_necesarios = 1;

    // Validación de espacio en la FAT
    t_list* bloques = fat_elegir_bloques(bloques_necesarios, cadena_vieja);
    if (!bloques) {
        log_info(loggerSTOR, "## ERROR - Falta de espacio en FAT al intentar guardar: %s", nombre);
        list_destroy_and_destroy_elements(cadena_vieja, free);
        pthread_mutex_unlock(&fs->mutex_fs);
        return OP_ERROR_SIN_ESPACIO;
    }

    uint32_t primer_bloque = *((uint32_t*)list_get(bloques, 0));

    // Registro anticipado de modificaciones
    uint32_t id_asiento = journal_iniciar_asiento();
    journal_registrar_op_dir(id_asiento, idx_libre, nombre, tamanio, primer_bloque);

    // Anotar en el journal los enlaces de la FAT y el contenido de los bloques
    uint32_t bytes_restantes = tamanio;
    const uint8_t* ptr_datos = (const uint8_t*)datos;

    for (int i = 0; i < list_size(cadena_vieja); i++) {
        uint32_t nro_bloque = *((uint32_t*)list_get(cadena_vieja, i));
        journal_registrar_op_fat(id_asiento, nro_bloque, FAT_ENTRY_FREE);
    }

    for (int i = 0; i < list_size(bloques); i++) {
        uint32_t bloque_actual = *((uint32_t*)list_get(bloques, i));
        uint32_t sig_bloque = (i + 1 < list_size(bloques)) ? *((uint32_t*)list_get(bloques, i + 1)) : FAT_ENTRY_EOF;

        journal_registrar_op_fat(id_asiento, bloque_actual, sig_bloque);

        uint32_t bytes_a_grabar = configSTOR->tam_bloque;
        if (bytes_restantes < bytes_a_grabar) bytes_a_grabar = bytes_restantes;
        char buffer_bloque[configSTOR->tam_bloque];
        memset(buffer_bloque, 0, sizeof(buffer_bloque));
        if (bytes_a_grabar > 0) {
            memcpy(buffer_bloque, ptr_datos, bytes_a_grabar);
            ptr_datos += bytes_a_grabar;
            bytes_restantes -= bytes_a_grabar;
        }

        journal_registrar_op_write(id_asiento, bloque_actual, buffer_bloque, configSTOR->tam_bloque);
    }

    journal_commitear_asiento(id_asiento);

    // Liberar la cadena vieja
    for (int i = 0; i < list_size(cadena_vieja); i++) {
        uint32_t nro_bloque = *((uint32_t*)list_get(cadena_vieja, i));
        fat_liberar_bloque(nro_bloque);
    }

    // Escritura en el Filesystem real
    bytes_restantes = tamanio;
    ptr_datos = (const uint8_t*)datos;

    for (int i = 0; i < list_size(bloques); i++) {
        uint32_t bloque_actual = *((uint32_t*)list_get(bloques, i));
        uint32_t bytes_a_grabar = configSTOR->tam_bloque;
        if (bytes_restantes < bytes_a_grabar) bytes_a_grabar = bytes_restantes;
        char buffer_bloque[configSTOR->tam_bloque];
        memset(buffer_bloque, 0, sizeof(buffer_bloque));
        if (bytes_a_grabar > 0) {
            memcpy(buffer_bloque, ptr_datos, bytes_a_grabar);
            ptr_datos += bytes_a_grabar;
            bytes_restantes -= bytes_a_grabar;
        }
        uint32_t sig_bloque = (i + 1 < list_size(bloques)) ? *((uint32_t*)list_get(bloques, i + 1)) : FAT_ENTRY_EOF;
        fat_asignar_siguiente(bloque_actual, sig_bloque);
        escribir_bloque(bloque_actual, buffer_bloque);
        log_info(loggerSTOR, "## Acceso Bloque - Checkpoint: %s - Bloque: %u", nombre, bloque_actual);
    }

    // Actualizar entrada del Directorio
    aplicar_retardo_bloque();
    dir[idx_libre].estado = 1;
    strncpy(dir[idx_libre].nombre, nombre, sizeof(dir[idx_libre].nombre) - 1);
    dir[idx_libre].tamanio = tamanio;
    dir[idx_libre].primer_bloque = primer_bloque;

    // Asiento completamente aplicado
    journal_marcar_applied(id_asiento);
    log_info(loggerSTOR, "## Guardado Checkpoint: %s - Tamaño: %u completada", nombre, tamanio);

    list_destroy_and_destroy_elements(bloques, free);
    list_destroy_and_destroy_elements(cadena_vieja, free);
    pthread_mutex_unlock(&fs->mutex_fs);
    return OP_EXITO;
}

t_resp_operacion cargar_checkpoint(const char* nombre, void** buffer_salida, uint32_t* tamanio_salida) {
    log_info(loggerSTOR, "## Solicitud Cargar Checkpoint: %s", nombre);
    pthread_mutex_lock(&fs->mutex_fs);

    t_directorio_entry* dir = get_tabla_directorio();
    uint32_t max_entradas = cant_max_entradas_directorio();
    int idx = -1;
    
    for (uint32_t i = 0; i < max_entradas; i++) {
        acceso_directorio(i);
        if (dir[i].estado == 1 && strcmp(dir[i].nombre, nombre) == 0) {
            idx = i;
            break;
        }
    }
    if (idx == -1) {
        pthread_mutex_unlock(&fs->mutex_fs);
        return OP_ERROR_NO_EXISTE;
    }

    uint32_t tamanio = dir[idx].tamanio;
    t_list* bloques = fat_obtener_cadena(dir[idx].primer_bloque);
    void* datos = malloc(tamanio > 0 ? tamanio : 1);
    uint32_t bytes_leidos = 0;
    char buffer_bloque[configSTOR->tam_bloque];

    for (int i = 0; i < list_size(bloques) && bytes_leidos < tamanio; i++) {
        uint32_t nro_bloque = *((uint32_t*)list_get(bloques, i));
        leer_bloque(nro_bloque, buffer_bloque);
        
        log_info(loggerSTOR, "## Acceso Bloque - Checkpoint: %s - Bloque: %u", nombre, nro_bloque);
        uint32_t por_copiar = configSTOR->tam_bloque;
        if (bytes_leidos + por_copiar > tamanio) {
            por_copiar = tamanio - bytes_leidos;
        }
        memcpy((char*)datos + bytes_leidos, buffer_bloque, por_copiar);
        bytes_leidos += por_copiar;
    }

    *buffer_salida = datos;
    *tamanio_salida = tamanio;
   
    log_info(loggerSTOR, "## Carga Checkpoint: %s - Tamaño: %u completada", nombre, tamanio);
    
    list_destroy_and_destroy_elements(bloques, free);
    pthread_mutex_unlock(&fs->mutex_fs);
    return OP_EXITO;
}

t_resp_operacion eliminar_checkpoint(const char* nombre) {
    log_info(loggerSTOR, "## Solicitud Eliminacion Checkpoint: %s", nombre);
    pthread_mutex_lock(&fs->mutex_fs);

    t_directorio_entry* dir = get_tabla_directorio();
    uint32_t max_entradas = cant_max_entradas_directorio();

    int idx = -1;
    for (uint32_t i = 0; i < max_entradas; i++) {
        acceso_directorio(i);
        if (dir[i].estado == 1 && strcmp(dir[i].nombre, nombre) == 0) {
            idx = i;
            break;
        }
    }
    if (idx == -1) {
        pthread_mutex_unlock(&fs->mutex_fs);
        return OP_ERROR_NO_EXISTE;
    }

    uint32_t tamanio = dir[idx].tamanio;
    uint32_t primer_bloque = dir[idx].primer_bloque;
    t_list* bloques = fat_obtener_cadena(primer_bloque);

    // Anotar la baja 
    uint32_t id_asiento = journal_iniciar_asiento();
    journal_registrar_op_dir(id_asiento, idx, "", 0, 0);

    for (int i = 0; i < list_size(bloques); i++) {
        uint32_t nro_bloque = *((uint32_t*)list_get(bloques, i));
        journal_registrar_op_fat(id_asiento, nro_bloque, FAT_ENTRY_FREE);
    }

    journal_commitear_asiento(id_asiento);

    // Aplicar en el Filesystem 
    fat_liberar_cadena(primer_bloque);

    aplicar_retardo_bloque();
    dir[idx].estado = 0;
    memset(dir[idx].nombre, 0, sizeof(dir[idx].nombre));
    dir[idx].tamanio = 0;
    dir[idx].primer_bloque = 0;

    journal_marcar_applied(id_asiento);
    log_info(loggerSTOR, "## Eliminacion Checkpoint: %s - Tamaño: %u completada", nombre, tamanio);

    list_destroy_and_destroy_elements(bloques, free);
    pthread_mutex_unlock(&fs->mutex_fs);
    return OP_EXITO;
}