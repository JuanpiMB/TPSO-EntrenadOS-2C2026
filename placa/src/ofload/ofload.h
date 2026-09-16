#ifndef OFLOAD_H_
#define OFLOAD_H_

#include <stdbool.h>

bool offload_tiene_espacio(int cant_paginas_nuevas);

void offload_reservar_pagina(int jid, int idx);


#endif