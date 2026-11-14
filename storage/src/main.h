#ifndef MAIN_H_
#define MAIN_H_
 
#include <utilsStorage/configStorage.h>
#include <utilsStorage/sharedStorage.h>
#include <fs/filesystem.h> 
#include <consola.h>
#include <journal/journal.h>
#include <journal/recovery.h>
#include <operaciones.h>

void* atender_cliente(void* arg);
 
#endif /* MAIN_H_ */