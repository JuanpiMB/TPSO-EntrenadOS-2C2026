#include <fs/FAT.h>

// Cada acceso a una entrada de la FAT tiene el retardo de acceso a bloque
static void log_acceso_fat(uint32_t nro_entrada, uint32_t valor) {
    aplicar_retardo_bloque();
    log_info(loggerSTOR, "## Acceso FAT - Entrada: %u - Valor: 0x%08X", nro_entrada, valor);
}

static bool lista_contiene(t_list* lista, uint32_t nro) {
    for (int i = 0; i < list_size(lista); i++) {
        uint32_t elem_lista = *((uint32_t*) list_get(lista, i));
        if (elem_lista == nro) return true;
    }
    return false;
}

t_list* fat_elegir_bloques(uint32_t cant_bloques, t_list* cadena_vieja){
    t_list* elegidos = list_create();
    uint32_t* fat = get_tabla_fat();
    for (uint32_t i = fs->bloque_inicio_datos; i < (uint32_t)configSTOR->cant_bloques; i++) {
        if (fat[i] == FAT_ENTRY_FREE || lista_contiene(cadena_vieja, i)) {
            uint32_t* ptr = malloc(sizeof(uint32_t));
            *ptr = i;
            list_add(elegidos, ptr);

            if (list_size(elegidos) == cant_bloques) {
                return elegidos;   // ya están todos
            }
        }
    }
    list_destroy_and_destroy_elements(elegidos, free);
    return NULL;
}

uint32_t fat_obtener_siguiente(uint32_t nro_bloque) {
    uint32_t* fat = get_tabla_fat();
    uint32_t valor = fat[nro_bloque];
    log_acceso_fat(nro_bloque, valor);
    return valor & FAT_ENTRY_MASK;
}

void fat_asignar_siguiente(uint32_t bloque_actual, uint32_t siguiente_bloque) {
    uint32_t* fat = get_tabla_fat();
    fat[bloque_actual] = siguiente_bloque;
    log_acceso_fat(bloque_actual, siguiente_bloque);
}

void fat_liberar_bloque(uint32_t nro_bloque) {
    fat_asignar_siguiente(nro_bloque, FAT_ENTRY_FREE);
}

uint32_t fat_buscar_bloque_libre(void) {
    uint32_t* fat = get_tabla_fat();
    for (uint32_t i = fs->bloque_inicio_datos; i < (uint32_t)configSTOR->cant_bloques; i++) {
        if (fat[i] == FAT_ENTRY_FREE) {
            return i;
        }
    }
    return 0; // 0 indica que no hay espacio disponible
}

uint32_t fat_contar_bloques_libres(void) {
    uint32_t* fat = get_tabla_fat();
    uint32_t libres = 0;
    for (uint32_t i = fs->bloque_inicio_datos; i < (uint32_t)configSTOR->cant_bloques; i++) {
        if (fat[i] == FAT_ENTRY_FREE) {
            libres++;
        }
    }
    return libres;
}

t_list* fat_obtener_cadena(uint32_t primer_bloque) {
    t_list* bloques = list_create();
    uint32_t actual = primer_bloque;
    while (actual != (FAT_ENTRY_EOF & FAT_ENTRY_MASK) && actual != FAT_ENTRY_FREE && actual != (FAT_ENTRY_RESERVED & FAT_ENTRY_MASK)) {
        uint32_t* bloque_ptr = malloc(sizeof(uint32_t));
        *bloque_ptr = actual;
        list_add(bloques, bloque_ptr);
        actual = fat_obtener_siguiente(actual);
    }
    return bloques;
}   

t_list* fat_reservar_cadena(uint32_t cant_bloques) {
    if (fat_contar_bloques_libres() < cant_bloques) {
        return NULL;
    }
    t_list* reservados = list_create();
    uint32_t anterior = 0;
    for (uint32_t i = 0; i < cant_bloques; i++) {
        uint32_t libre = fat_buscar_bloque_libre();
        fat_asignar_siguiente(libre, FAT_ENTRY_EOF);
        if (i > 0) {
            fat_asignar_siguiente(anterior, libre);
        }
        uint32_t* ptr = malloc(sizeof(uint32_t));
        *ptr = libre;
        list_add(reservados, ptr);
        anterior = libre;
    }
    return reservados;
}

void fat_liberar_cadena(uint32_t primer_bloque) {
    t_list* cadena = fat_obtener_cadena(primer_bloque);
    for (int i = 0; i < list_size(cadena); i++) {
        uint32_t* b = list_get(cadena, i);
        fat_liberar_bloque(*b);
    }
    list_destroy_and_destroy_elements(cadena, free);
} 