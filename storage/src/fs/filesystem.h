#ifndef FILESYSTEM_H_
#define FILESYSTEM_H_

#include <fs/fs_estructuras.h>
#include <utilsStorage/configStorage.h>

typedef struct {
    int fd;
    void* memoria_mapeada; 
    size_t tamanio_total;
    uint32_t bloques_fat;
    uint32_t bloque_inicio_fat;
    uint32_t bloque_inicio_directorio;
    uint32_t bloque_inicio_datos;
    uint32_t cant_bloques_datos;
    pthread_mutex_t mutex_fs; 
} t_filesystem;

extern t_filesystem* fs;

uint32_t cant_max_entradas_directorio(void);

void iniciar_filesystem(void);
void formatear_filesystem(void);
void destruir_filesystem(void);

// Retardo de acceso a bloque (datos, directorio o FAT)
void aplicar_retardo_bloque(void);
void acceso_directorio(uint32_t idx_entrada);

// Lectura y escritura de bloques con simulación de retardo
void leer_bloque(uint32_t nro_bloque, void* buffer_destino);
void escribir_bloque(uint32_t nro_bloque, const void* buffer_origen);

// Punteros directos a las regiones en memoria
t_superbloque* get_superbloque(void);
uint32_t* get_tabla_fat(void);
t_directorio_entry* get_tabla_directorio(void);
void* get_bloque_ptr(uint32_t nro_bloque);

#endif /* FILESYSTEM_H_ */