#ifndef OFLOAD_H_
#define OFLOAD_H_

#include <stdint.h>
#include <stdbool.h>

bool offload_tiene_espacio(uint32_t cant_paginas_nuevas);
void offload_reservar_pagina(uint32_t jid, uint32_t idx);
void offload_liberar_pagina(uint32_t jid, uint32_t idx);

void offload_leer_pagina(uint32_t jid, uint32_t idx, void* buffer_destino);
void offload_escribir_pagina(uint32_t jid, uint32_t idx, const void* buffer_origen);

#endif /* OFLOAD_H_ */