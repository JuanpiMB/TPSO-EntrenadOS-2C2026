#include <fs/filesystem.h>

t_filesystem* fs = NULL;

// RETARDO_ACCESO_BLOQUE se aplica a cualquier bloque del volumen:
// datos, directorio y entradas de la FAT (enunciado, archivo de configuración del Storage)
void aplicar_retardo_bloque(void) {
    if (configSTOR->retardo_acceso_bloque > 0) {
        usleep(configSTOR->retardo_acceso_bloque * 1000);
    }
}

// Al recorrer el directorio, cada vez que se entra a un bloque nuevo cuenta como un acceso
void acceso_directorio(uint32_t idx_entrada) {
    uint32_t entradas_por_bloque = configSTOR->tam_bloque / sizeof(t_directorio_entry);
    if (entradas_por_bloque == 0 || idx_entrada % entradas_por_bloque == 0) {
        aplicar_retardo_bloque();
    }
}

uint32_t cant_max_entradas_directorio(void) {
    return (configSTOR->bloques_directorio * configSTOR->tam_bloque) / sizeof(t_directorio_entry);
}

void formatear_filesystem(void) {
    log_info(loggerSTOR, "Formateando filesystem...");

    // 1. Limpiar todo el archivo con ceros
    memset(fs->memoria_mapeada, 0, fs->tamanio_total);

    // 2. Escribir Superbloque en Bloque 0
    t_superbloque* sb = get_superbloque();
    memcpy(sb->magic_number, FS_MAGIC_NUMBER, FS_MAGIC_LEN);
    sb->tam_bloque = configSTOR->tam_bloque;
    sb->cant_bloques = configSTOR->cant_bloques;
    sb->bloques_directorio = configSTOR->bloques_directorio;

    // 3. Escribir tabla FAT
    uint32_t* fat = get_tabla_fat();
    uint32_t primer_bloque_datos = fs->bloque_inicio_datos;
    // Los bloques ocupados por Superbloque, FAT y Directorio son RESERVADOS (0x0FFFFFFE)
    for (uint32_t i = 0; i < primer_bloque_datos; i++) {
        fat[i] = FAT_ENTRY_RESERVED;
    }
    // El resto de los bloques son bloques de datos LIBRES (0x00000000)
    for (uint32_t i = primer_bloque_datos; i < (uint32_t)configSTOR->cant_bloques; i++) {
        fat[i] = FAT_ENTRY_FREE;
    }

    // 4. Directorio: todas las entradas libres (estado = 0, ya está en 0 por memset)
    if(msync(fs->memoria_mapeada, fs->tamanio_total, MS_SYNC) == -1){
        log_error(loggerSTOR, "Fallo al formatear");
    } else {    
        log_info(loggerSTOR, "Filesystem formateado correctamente.");
    }
}

t_superbloque* get_superbloque(void) {
    return (t_superbloque*)fs->memoria_mapeada;
}

uint32_t* get_tabla_fat(void) {
    return (uint32_t*)((char*)fs->memoria_mapeada + (fs->bloque_inicio_fat * configSTOR->tam_bloque));
}

void iniciar_filesystem(void) {
    fs = malloc(sizeof(t_filesystem));
    pthread_mutex_init(&fs->mutex_fs, NULL);

    fs->tamanio_total = (size_t)configSTOR->cant_bloques * configSTOR->tam_bloque;
    
    // Cálculo de bloques de la FAT
    size_t tamanio_fat_bytes = (size_t)configSTOR->cant_bloques * sizeof(uint32_t);
    fs->bloques_fat = (tamanio_fat_bytes + configSTOR->tam_bloque - 1) / configSTOR->tam_bloque;
    fs->bloque_inicio_fat = 1;
    fs->bloque_inicio_directorio = fs->bloque_inicio_fat + fs->bloques_fat;
    fs->bloque_inicio_datos = fs->bloque_inicio_directorio + configSTOR->bloques_directorio;
    fs->cant_bloques_datos = configSTOR->cant_bloques - fs->bloque_inicio_datos;

    // Crear automáticamente la carpeta si no existe en el sistema
    struct stat st = {0};
    if (stat(configSTOR->path_storage, &st) == -1) {
        mkdir(configSTOR->path_storage, 0775);
    }

    // Ruta completa al archivo binario del filesystem
    char path_archivo[512];
    size_t len = strlen(configSTOR->path_storage);
    
    if (len > 0 && configSTOR->path_storage[len - 1] == '/') {
        snprintf(path_archivo, sizeof(path_archivo), "%sfs.bin", configSTOR->path_storage);
    } else {
        snprintf(path_archivo, sizeof(path_archivo), "%s/fs.bin", configSTOR->path_storage);
    }

    bool existe = (access(path_archivo, F_OK) == 0);

    // Abrir o crear el archivo
    fs->fd = open(path_archivo, O_RDWR | O_CREAT, 0664);
    if (fs->fd == -1) {
        log_error(loggerSTOR, "No se pudo abrir/crear el archivo de filesystem: %s", path_archivo);
        exit(EXIT_FAILURE);
    }
    if (!existe) {
        // Redimensionar archivo al tamaño total del volumen
        if (ftruncate(fs->fd, fs->tamanio_total) != 0) {
            log_error(loggerSTOR, "Error al truncar el archivo del filesystem");
            exit(EXIT_FAILURE);
        }
    }
    // Mapear archivo a memoria virtual
    fs->memoria_mapeada = mmap(NULL, fs->tamanio_total, PROT_READ | PROT_WRITE, MAP_SHARED, fs->fd, 0);
    if (fs->memoria_mapeada == MAP_FAILED) {
        log_error(loggerSTOR, "Error mapeando el filesystem");
        exit(EXIT_FAILURE);
    }
    if (!existe) {
        formatear_filesystem();
    } else {
        // Validar que el filesystem existente tenga la firma correcta
        t_superbloque* sb = get_superbloque();
        if (memcmp(sb->magic_number, FS_MAGIC_NUMBER, FS_MAGIC_LEN) != 0) {
            log_warning(loggerSTOR, "Firma del filesystem invalida. Reformateando...");
            formatear_filesystem();
        } else {
            log_info(loggerSTOR, "Filesystem montado exitosamente desde disco.");
        }
    }
}

t_directorio_entry* get_tabla_directorio(void) {
    return (t_directorio_entry*)((char*)fs->memoria_mapeada + (fs->bloque_inicio_directorio * configSTOR->tam_bloque));
}

void* get_bloque_ptr(uint32_t nro_bloque) {
    return (char*)fs->memoria_mapeada + (nro_bloque * configSTOR->tam_bloque);
}

void leer_bloque(uint32_t nro_bloque, void* buffer_destino) {
    aplicar_retardo_bloque();
    void* origen = get_bloque_ptr(nro_bloque);
    memcpy(buffer_destino, origen, configSTOR->tam_bloque);
}

void escribir_bloque(uint32_t nro_bloque, const void* buffer_origen) {
    aplicar_retardo_bloque();
    void* destino = get_bloque_ptr(nro_bloque);
    memcpy(destino, buffer_origen, configSTOR->tam_bloque);
    msync(destino, configSTOR->tam_bloque, MS_ASYNC);
}
void destruir_filesystem(void) {
    if (fs) {
        msync(fs->memoria_mapeada, fs->tamanio_total, MS_SYNC);
        munmap(fs->memoria_mapeada, fs->tamanio_total);
        close(fs->fd);
        pthread_mutex_destroy(&fs->mutex_fs);
        free(fs);
        fs = NULL;
    }
}