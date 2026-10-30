#include <fs/filesystem.h>

t_filesystem* fs = NULL;

static void aplicar_retardo_bloque(void) {
    if (configSTOR->retardo_acceso_bloque > 0) {
        usleep(configSTOR->retardo_acceso_bloque * 1000);
    }
}

uint32_t cant_max_entradas_directorio(void) {
    return (configSTOR->bloques_directorio * configSTOR->tam_bloque) / sizeof(t_directorio_entry);
}