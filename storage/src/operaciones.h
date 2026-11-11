#ifndef OPERACIONES_H_
#define OPERACIONES_H_

#include <utilsStorage/configStorage.h>
#include <fs/filesystem.h>
#include <fs/FAT.h>
#include <journal/journal.h>

typedef enum {
    OP_EXITO,
    OP_ERROR_SIN_ESPACIO,
    OP_ERROR_NO_EXISTE
} t_resp_operacion;

t_resp_operacion guardar_checkpoint(const char* nombre, const void* datos, uint32_t tamanio);

#endif /* OPERACIONES_H_ */