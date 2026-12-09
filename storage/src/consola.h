#ifndef CONSOLA_H_
#define CONSOLA_H_

#include <utilsStorage/configStorage.h>
#include <fs/filesystem.h>
#include <fs/FAT.h>
#include <readline/readline.h>
#include <readline/history.h>
#include <operaciones.h>

void* iniciar_consola(void* arg);

#endif /* CONSOLA_H_ */