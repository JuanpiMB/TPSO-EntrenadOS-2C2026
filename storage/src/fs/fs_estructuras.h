#ifndef FS_ESTRUCTURAS_H_
#define FS_ESTRUCTURAS_H_ 

#include <utilsStorage/sharedStorage.h>

#define FS_MAGIC_NUMBER "FAT32_TRAIN"
#define FS_MAGIC_LEN 11

#define FAT_ENTRY_FREE       0x00000000
#define FAT_ENTRY_EOF        0x0FFFFFFF
#define FAT_ENTRY_RESERVED   0x0FFFFFFE
#define FAT_ENTRY_MASK       0x0FFFFFFF // 28 bits menos significativos

// Superbloque: ocupa el Bloque 0
typedef struct __attribute__((packed)) {
    char magic_number[FS_MAGIC_LEN];     // 11 bytes: "FAT32_TRAIN"
    uint32_t tam_bloque;                 // 4 bytes
    uint32_t cant_bloques;               // 4 bytes
    uint32_t bloques_directorio;         // 4 bytes
} t_superbloque;

typedef struct __attribute__((packed)){
    uint8_t  estado;          // 1 byte (0: libre, 1: ocupada)
    char     nombre[23];      // 23 bytes (terminada en '\0')
    uint32_t tamanio;         // 4 bytes (en bytes)
    uint32_t primer_bloque;   // 4 bytes
} t_directorio_entry;

#endif /* FS_ESTRUCTURAS_H_ */      