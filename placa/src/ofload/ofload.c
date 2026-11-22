#include "ofload.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <pthread.h>
#include <fcntl.h>   
#include <unistd.h>

#include "utilsPlaca/configPlaca.h"


typedef struct {
    bool     ocupado;
    uint32_t jid;
    uint32_t pagina;
} t_bloque;

static int       fd_offload = -1;
static t_bloque* bloques;
static uint32_t  cant_bloques;
static uint32_t  tam_pag;
static uint32_t  retardo_ms;
static pthread_mutex_t mutex_offload = PTHREAD_MUTEX_INITIALIZER;

void inicializar_offload(const char* path, uint32_t tam_offload,
                         uint32_t tam_pagina, uint32_t retardo) {
    tam_pag      = tam_pagina;
    retardo_ms   = retardo;
    cant_bloques = tam_offload / tam_pagina;
    bloques      = calloc(cant_bloques, sizeof(t_bloque));

    fd_offload = open(path, O_RDWR | O_CREAT | O_TRUNC, 0664); 
    if (fd_offload == -1 || ftruncate(fd_offload, tam_offload) == -1) {
        perror("Offload");
        exit(EXIT_FAILURE);
    }
}

void destruir_offload(void) {
    close(fd_offload);
    free(bloques);
}


static int buscar_pagina(uint32_t jid, uint32_t pagina) {
    for (uint32_t i = 0; i < cant_bloques; i++)
        if (bloques[i].ocupado && bloques[i].jid == jid && bloques[i].pagina == pagina)
            return (int) i;
    return -1;
}


bool offload_reservar_paginas(uint32_t jid, uint32_t pagina_inicio, uint32_t cantidad) {
    pthread_mutex_lock(&mutex_offload);

    uint32_t libres = 0;
    for (uint32_t i = 0; i < cant_bloques; i++)
        if (!bloques[i].ocupado) libres++;

    if (libres < cantidad) {
        pthread_mutex_unlock(&mutex_offload);
        return false;
    }

    char* ceros = calloc(1, tam_pag);
    uint32_t asignadas = 0;
    for (uint32_t i = 0; i < cant_bloques && asignadas < cantidad; i++) {
        if (bloques[i].ocupado) continue;
        bloques[i].ocupado = true;
        bloques[i].jid     = jid;
        bloques[i].pagina  = pagina_inicio + asignadas;
        // que una página nueva no herede basura de un dueño anterior
        pwrite(fd_offload, ceros, tam_pag, (off_t) i * tam_pag);
        asignadas++;
    }
    free(ceros);

    pthread_mutex_unlock(&mutex_offload);
    return true;
}

void offload_liberar_pagina(uint32_t jid, uint32_t pagina) {
    pthread_mutex_lock(&mutex_offload);
    int b = buscar_pagina(jid, pagina);
    if (b != -1) bloques[b].ocupado = false;
    pthread_mutex_unlock(&mutex_offload);
}

void offload_leer_pagina(uint32_t jid, uint32_t pagina, void* buffer_destino) {
    pthread_mutex_lock(&mutex_offload);
    usleep(retardo_ms * 1000);     

    int b = buscar_pagina(jid, pagina);
    if (b != -1)
        pread(fd_offload, buffer_destino, tam_pag, (off_t) b * tam_pag);
    else
        memset(buffer_destino, 0, tam_pag);
    pthread_mutex_unlock(&mutex_offload);
}

void offload_escribir_pagina(uint32_t jid, uint32_t pagina, const void* buffer_origen) {
    pthread_mutex_lock(&mutex_offload);
    usleep(retardo_ms * 1000);
    int b = buscar_pagina(jid, pagina);
    if (b != -1)
        pwrite(fd_offload, buffer_origen, tam_pag, (off_t) b * tam_pag);
    pthread_mutex_unlock(&mutex_offload);
}

void offload_info(uint32_t* ocupados, uint32_t* totales) {
    pthread_mutex_lock(&mutex_offload);
    uint32_t n = 0;
    for (uint32_t i = 0; i < cant_bloques; i++) if (bloques[i].ocupado) n++;
    *ocupados = n;
    *totales = cant_bloques;
    pthread_mutex_unlock(&mutex_offload);
}