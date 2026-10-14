#ifndef FILESYSTEM_H_
#define FILESYSTEM_H_

#include <fs/fs_estructuras.h>
#include <utilsStorage/configStorage.h>

typedef struct {
    int fd;
    void* memoria_mapeada; // Mapeo con mmap para acceso eficiente y directo
    size_t tamanio_total;
    uint32_t bloques_fat;
    uint32_t bloque_inicio_fat;
    uint32_t bloque_inicio_directorio;
    uint32_t bloque_inicio_datos;
    uint32_t cant_bloques_datos;
    pthread_mutex_t mutex_fs; // Concurrencia segura
} t_filesystem;

extern t_filesystem* fs;

uint32_t cant_max_entradas_directorio(void);

#endif /* FILESYSTEM_H_ */