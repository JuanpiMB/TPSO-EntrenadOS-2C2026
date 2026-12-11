#include "recovery.h"

static size_t hex_a_bytes_rec(const char* hex, uint8_t* dst, size_t max_bytes) {
    size_t len = strlen(hex);
    size_t bytes = len / 2;
    if (bytes > max_bytes) bytes = max_bytes;
    for (size_t i = 0; i < bytes; i++) {
        sscanf(hex + (i * 2), "%02hhx", &dst[i]);
    }
    return bytes;
}

// Re-aplica las operaciones de un asiento en el Filesystem real 
static void reaplicar_operaciones(t_list* operaciones) {
    for (int i = 0; i < list_size(operaciones); i++) {
        t_rec_operacion* op = list_get(operaciones, i);
        switch (op->tipo) {
            case REC_OP_DIR: {
                t_directorio_entry* dir = get_tabla_directorio();
                aplicar_retardo_bloque();
                // Si el tamaño o primer bloque son > 0, está ocupada (1), si no es un borrado (0)
                if (op->tamanio > 0 || op->primer_bloque > 0) {
                    dir[op->idx_dir].estado = 1;
                    strncpy(dir[op->idx_dir].nombre, op->nombre, sizeof(dir[op->idx_dir].nombre) - 1);
                    dir[op->idx_dir].tamanio = op->tamanio;
                    dir[op->idx_dir].primer_bloque = op->primer_bloque;
                } else {
                    dir[op->idx_dir].estado = 0;
                    memset(dir[op->idx_dir].nombre, 0, sizeof(dir[op->idx_dir].nombre));
                    dir[op->idx_dir].tamanio = 0;
                    dir[op->idx_dir].primer_bloque = 0;
                }
                break;
            }
            case REC_OP_FAT: {
                uint32_t* fat = get_tabla_fat();
                aplicar_retardo_bloque();
                fat[op->fat_entrada] = op->fat_valor;
                break;
            }
            case REC_OP_WRITE: {
                char buffer[configSTOR->tam_bloque];
                memset(buffer, 0, sizeof(buffer));
                memcpy(buffer, op->write_contenido, op->write_tamanio);
                escribir_bloque(op->write_bloque, buffer);
                break;
            }
        }
    }
}

static void liberar_operacion(void* elemento) {
    t_rec_operacion* op = (t_rec_operacion*)elemento;
    if (op->tipo == REC_OP_WRITE && op->write_contenido) {
        free(op->write_contenido);
    }
    free(op);
}

// Resuelve el estado de un asiento según sus marcas:
//  - COMMIT sin APPLIED: se re-aplica en el FS -> APLICADO
//  - COMMIT y APPLIED: ya estaba en el FS, no se vuelve a aplicar -> DESCARTADO (lo indica el enunciado)
//  - sin COMMIT: quedó a medias, no se aplica -> DESCARTADO
static void resolver_asiento_actual(uint32_t id_actual, bool tiene_commit, bool tiene_applied, t_list* operaciones_asiento) {
    if (id_actual == 0) return;

    journal_actualizar_siguiente_id(id_actual);
    
    if (tiene_commit && !tiene_applied) {
        reaplicar_operaciones(operaciones_asiento);
        journal_marcar_applied(id_actual);
        log_info(loggerSTOR, "## Recuperación - Asiento: %u - APLICADO", id_actual);
    } else if (tiene_commit && tiene_applied) {
        // Enunciado: "Un asiento con ambas marcas presentes (commit y applied) será descartado"
        log_info(loggerSTOR, "## Recuperación - Asiento: %u - DESCARTADO", id_actual);
    } else {
        log_info(loggerSTOR, "## Recuperación - Asiento: %u - DESCARTADO", id_actual);
    }
    list_clean_and_destroy_elements(operaciones_asiento, liberar_operacion);
}

void ejecutar_recuperacion_journal(void) {
    char path_journal[512];

    size_t len = strlen(configSTOR->path_storage);
    if (len > 0 && configSTOR->path_storage[len - 1] == '/') {
        snprintf(path_journal, sizeof(path_journal), "%sjournal.log", configSTOR->path_storage);
    } else {
        snprintf(path_journal, sizeof(path_journal), "%s/journal.log", configSTOR->path_storage);
    }
    FILE* arch = fopen(path_journal, "r");
    if (!arch) {
        return; 
    }

    char linea[1024];
    uint32_t id_actual = 0;
    bool tiene_commit = false;
    bool tiene_applied = false;
    t_list* operaciones_asiento = list_create();

    // Leemos el journal línea por línea
    while (fgets(linea, sizeof(linea), arch)) {
        linea[strcspn(linea, "\r\n")] = 0;
        uint32_t id_leido;

        if (sscanf(linea, "RECORD_STARTED: %u", &id_leido) == 1) {
            // Si había un asiento previo en proceso, lo resuelve antes de empezar el nuevo
            resolver_asiento_actual(id_actual, tiene_commit, tiene_applied, operaciones_asiento);
            id_actual = id_leido;
            tiene_commit = false;
            tiene_applied = false;

        } else if (sscanf(linea, "RECORD_COMMITED %u", &id_leido) == 1) {
            if (id_leido == id_actual) tiene_commit = true;

        } else if (sscanf(linea, "RECORD_APPLIED %u", &id_leido) == 1) {
            if (id_leido == id_actual) tiene_applied = true;

        } else if (strncmp(linea, "OP_DIR:", 7) == 0) {
            // calloc: si el sscanf corta antes de tiempo, los campos quedan en 0 y no con basura
            t_rec_operacion* op = calloc(1, sizeof(t_rec_operacion));
            op->tipo = REC_OP_DIR;
            int leidos = sscanf(linea, "OP_DIR: Directorio %u - Checkpoint \"%23[^\"]\" - Tamaño %u - Bloque Inicial 0x%X",
                   &op->idx_dir, op->nombre, &op->tamanio, &op->primer_bloque);
            if (leidos < 1) {
                // Línea mal formada (ni siquiera tiene el índice): se ignora
                free(op);
                continue;
            }
            if (leidos < 4) {
                // Borrado: se escribe Checkpoint "" y %[^\"] necesita al menos un carácter,
                // así que el sscanf corta en el nombre. La entrada se re-aplica como libre.
                op->nombre[0] = '\0';
                op->tamanio = 0;
                op->primer_bloque = 0;
            }
            list_add(operaciones_asiento, op);

        } else if (strncmp(linea, "OP_FAT:", 7) == 0) {
            t_rec_operacion* op = malloc(sizeof(t_rec_operacion));
            op->tipo = REC_OP_FAT;
            sscanf(linea, "OP_FAT: Entrada 0x%X -> Valor 0x%X", &op->fat_entrada, &op->fat_valor);
            list_add(operaciones_asiento, op);
            
        } else if (strncmp(linea, "OP_WRITE:", 9) == 0) {
            t_rec_operacion* op = malloc(sizeof(t_rec_operacion));
            op->tipo = REC_OP_WRITE;
            char hex_contenido[512];
            sscanf(linea, "OP_WRITE: Bloque 0x%X - Contenido: %s", &op->write_bloque, hex_contenido);
            
            op->write_tamanio = strlen(hex_contenido) / 2;
            op->write_contenido = malloc(op->write_tamanio > 0 ? op->write_tamanio : 1);
            hex_a_bytes_rec(hex_contenido, op->write_contenido, op->write_tamanio);
            list_add(operaciones_asiento, op);
        }
    }
    // Procesar el último asiento del archivo
    resolver_asiento_actual(id_actual, tiene_commit, tiene_applied, operaciones_asiento);
    list_destroy(operaciones_asiento);
    fclose(arch);
}