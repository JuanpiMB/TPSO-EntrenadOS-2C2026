#ifndef RECOVERY_H_
#define RECOVERY_H_

#include <fs/filesystem.h>
#include <fs/FAT.h>
#include <journal/journal.h>

typedef enum {
    REC_OP_DIR,
    REC_OP_FAT,
    REC_OP_WRITE
} t_rec_tipo_op;

typedef struct {
    t_rec_tipo_op tipo;
    
    // Datos de OP_DIR
    uint32_t idx_dir;
    char     nombre[24];
    uint32_t tamanio;
    uint32_t primer_bloque;

    // Datos de OP_FAT
    uint32_t fat_entrada;
    uint32_t fat_valor;

    // Datos de OP_WRITE
    uint32_t write_bloque;
    uint8_t* write_contenido;
    size_t   write_tamanio;
} t_rec_operacion;

void ejecutar_recuperacion_journal(void);

#endif /* RECOVERY_H_ */