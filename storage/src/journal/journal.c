#include "journal.h"
static FILE* archivo_journal = NULL;
static uint32_t siguiente_id_asiento = 1;
static pthread_mutex_t mutex_journal = PTHREAD_MUTEX_INITIALIZER; 

void bytes_a_hex(const void* src, size_t len, char* dst) {
    const uint8_t* p = (const uint8_t*)src;
    for (size_t i = 0; i < len; i++) {
        sprintf(dst + (i * 2), "%02X", p[i]);
    }
    dst[len * 2] = '\0';
}

void iniciar_journal(void) {
    pthread_mutex_lock(&mutex_journal);
    char path_journal[512];
    size_t len = strlen(configSTOR->path_storage);
    if (len > 0 && configSTOR->path_storage[len - 1] == '/') {
        snprintf(path_journal, sizeof(path_journal), "%sjournal.log", configSTOR->path_storage);
    } else {
        snprintf(path_journal, sizeof(path_journal), "%s/journal.log", configSTOR->path_storage);
    }

    archivo_journal = fopen(path_journal, "a+");
    if (!archivo_journal) {
        log_error(loggerSTOR, "No se pudo abrir el archivo de Journal: %s", path_journal);
        exit(EXIT_FAILURE);
    }
    pthread_mutex_unlock(&mutex_journal);
}

uint32_t journal_iniciar_asiento(void) {
    pthread_mutex_lock(&mutex_journal);
    uint32_t id = siguiente_id_asiento++;
    
    fprintf(archivo_journal, "RECORD_STARTED: %u\n", id);
    fflush(archivo_journal);
    
    log_info(loggerSTOR, "## Asiento iniciado: %u", id);
    pthread_mutex_unlock(&mutex_journal);
    return id;
}

void journal_registrar_op_dir(uint32_t id_asiento, uint32_t idx_dir, const char* nombre, uint32_t tamanio, uint32_t primer_bloque) {
    pthread_mutex_lock(&mutex_journal);
    
    fprintf(archivo_journal, "OP_DIR: Directorio %u - Checkpoint \"%s\" - Tamaño %u - Bloque Inicial 0x%08X\n", idx_dir, nombre, tamanio, primer_bloque);
    fflush(archivo_journal);
   
    log_info(loggerSTOR, "## Asiento: %u - Modificacion: OP_DIR Directorio %u - Checkpoint \"%s\" - Tamaño %u - Bloque Inicial 0x%08X", id_asiento, idx_dir, nombre, tamanio, primer_bloque);
    pthread_mutex_unlock(&mutex_journal);
}

void journal_registrar_op_fat(uint32_t id_asiento, uint32_t nro_entrada, uint32_t valor) {
    pthread_mutex_lock(&mutex_journal);
    
    fprintf(archivo_journal, "OP_FAT: Entrada 0x%08X -> Valor 0x%08X\n", nro_entrada, valor);
    fflush(archivo_journal);
    
    log_info(loggerSTOR, "## Asiento: %u - Modificacion: OP_FAT Entrada 0x%08X -> Valor 0x%08X", id_asiento, nro_entrada, valor);
    pthread_mutex_unlock(&mutex_journal);
}

void journal_registrar_op_write(uint32_t id_asiento, uint32_t nro_bloque, const void* contenido, size_t tamanio) {
    pthread_mutex_lock(&mutex_journal);
    
    char hex_str[(tamanio * 2) + 1];
    bytes_a_hex(contenido, tamanio, hex_str);
    
    fprintf(archivo_journal, "OP_WRITE: Bloque 0x%08X - Contenido: %s\n", nro_bloque, hex_str);
    fflush(archivo_journal);
    
    log_info(loggerSTOR, "## Asiento: %u - Modificacion: OP_WRITE Bloque 0x%08X - Contenido: %s", id_asiento, nro_bloque, hex_str);
    pthread_mutex_unlock(&mutex_journal);
}

void journal_commitear_asiento(uint32_t id_asiento) {

    if (configSTOR->retardo_commit > 0) {
        usleep(configSTOR->retardo_commit * 1000);
    }
    pthread_mutex_lock(&mutex_journal);
    fprintf(archivo_journal, "RECORD_COMMITED %u\n", id_asiento);
  
    fflush(archivo_journal);
    fsync(fileno(archivo_journal));
    
    log_info(loggerSTOR, "## Nueva marca en asiento: %u: - COMMIT", id_asiento);
    pthread_mutex_unlock(&mutex_journal);
}

void journal_marcar_applied(uint32_t id_asiento) {
    pthread_mutex_lock(&mutex_journal);
    fprintf(archivo_journal, "RECORD_APPLIED %u\n", id_asiento);
    fflush(archivo_journal);
    
    log_info(loggerSTOR, "## Nueva marca en asiento: %u: - APPLIED", id_asiento);
    pthread_mutex_unlock(&mutex_journal);
}

void journal_actualizar_siguiente_id(uint32_t nuevo_id) {
    pthread_mutex_lock(&mutex_journal);
    if (nuevo_id >= siguiente_id_asiento) {
        siguiente_id_asiento = nuevo_id + 1;
    }
    pthread_mutex_unlock(&mutex_journal);
}

void destruir_journal(void) {
    pthread_mutex_lock(&mutex_journal);
    if (archivo_journal) {
        fflush(archivo_journal);
        fclose(archivo_journal);
        archivo_journal = NULL;
    }
    pthread_mutex_unlock(&mutex_journal);
}