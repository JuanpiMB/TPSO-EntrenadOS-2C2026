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
t_resp_operacion cargar_checkpoint(const char* nombre, void** buffer_salida, uint32_t* tamanio_salida);
t_resp_operacion eliminar_checkpoint(const char* nombre);

#endif /* OPERACIONES_H_ */