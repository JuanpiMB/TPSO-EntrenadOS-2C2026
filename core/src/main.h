#ifndef MAIN_H_
#define MAIN_H_
 
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
 
#include <utils/conexiones.h>
#include <utils/paquete.h>
#include <utilsCore/configCore.h>
#include "registros.h"
#include "instrucciones.h"
#include "ciclo.h"
 
 static bool esperar_handshake_ok(int sock);
#endif /* MAIN_H_ */