#ifndef OFLOAD_H_
#define OFLOAD_H_

#include <stdint.h>
#include <stdbool.h>


void inicializar_offload(const char* path, uint32_t tam_offload, uint32_t tam_pagina, uint32_t retardo_ms);
void destruir_offload(void);


bool offload_reservar_paginas(uint32_t jid, uint32_t pagina_inicio, uint32_t cantidad);
void offload_liberar_pagina(uint32_t jid, uint32_t idx);

void offload_leer_pagina(uint32_t jid, uint32_t idx, void* buffer_destino);
void offload_escribir_pagina(uint32_t jid, uint32_t idx, const void* buffer_origen);

void offload_info(uint32_t* ocupados, uint32_t* totales);

#endif /* OFLOAD_H_ */