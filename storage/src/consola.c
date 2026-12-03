#include "consola.h"
#include <fs/FAT.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdint.h>

static t_directorio_entry* buscar_archivo(const char* nombre) {
    t_directorio_entry* directorio = get_tabla_directorio();
    uint32_t entradas = cant_max_entradas_directorio();
    for (uint32_t i = 0; i < entradas; i++) {
        if (directorio[i].estado && strcmp(directorio[i].nombre, nombre) == 0) {
            return &directorio[i];
        }
    }
    return NULL;
}

static int valor_hex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    c = (char)toupper((unsigned char)c);
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static bool decodificar_hex(const char* texto, uint8_t** datos_out, uint32_t* tamanio_out) {
    size_t largo = strlen(texto);
    if (largo % 2 != 0 || largo / 2 > UINT32_MAX) return false;

    uint32_t tamanio = (uint32_t)(largo / 2);
    uint8_t* datos = malloc(tamanio ? tamanio : 1);
    if (datos == NULL) return false;

    for (uint32_t i = 0; i < tamanio; i++) {
        int alto = valor_hex(texto[i * 2]);
        int bajo = valor_hex(texto[i * 2 + 1]);
        if (alto < 0 || bajo < 0) {
            free(datos);
            return false;
        }
        datos[i] = (uint8_t)((alto << 4) | bajo);
    }

    *datos_out = datos;
    *tamanio_out = tamanio;
    return true;
}

static bool parsear_tamanio(const char* texto, uint32_t* tamanio_out) {
    char* fin = NULL;
    errno = 0;
    unsigned long valor = strtoul(texto, &fin, 10);
    if (errno != 0 || fin == texto || *fin != '\0' || valor > UINT32_MAX) return false;
    *tamanio_out = (uint32_t)valor;
    return true;
}

static void comando_info(void) {
    pthread_mutex_lock(&fs->mutex_fs);
    t_superbloque* sb = get_superbloque();
    uint32_t entradas_libres = 0;
    t_directorio_entry* directorio = get_tabla_directorio();
    uint32_t total_entradas = cant_max_entradas_directorio();
    for (uint32_t i = 0; i < total_entradas; i++) {
        if (!directorio[i].estado) entradas_libres++;
    }
    printf("INFO bloques=%u tam_bloque=%u directorio=%u magic=%.11s libres_datos=%u entradas_libres=%u\n",
           sb->cant_bloques, sb->tam_bloque, sb->bloques_directorio, sb->magic_number,
           fat_contar_bloques_libres(), entradas_libres);
    pthread_mutex_unlock(&fs->mutex_fs);
}

static void comando_ls(void) {
    pthread_mutex_lock(&fs->mutex_fs);
    t_directorio_entry* directorio = get_tabla_directorio();
    uint32_t entradas = cant_max_entradas_directorio();
    bool encontrado = false;
    for (uint32_t i = 0; i < entradas; i++) {
        printf("%s %u estado=%u primer_bloque=%u\n",
               directorio[i].nombre[0] ? directorio[i].nombre : "(vacio)",
               directorio[i].tamanio, directorio[i].estado, directorio[i].primer_bloque);
        if (directorio[i].estado) encontrado = true;
    }
    if (!encontrado) printf("(sin archivos)\n");
    pthread_mutex_unlock(&fs->mutex_fs);
}

static void comando_write(const char* nombre, const char* texto_hex) {
    if (nombre == NULL || texto_hex == NULL || nombre[0] == '\0' || strlen(nombre) >= sizeof(((t_directorio_entry*)0)->nombre)) {
        printf("ERROR nombre o datos invalidos\n");
        return;
    }

    size_t largo_hex = strlen(texto_hex);
    uint64_t capacidad = (uint64_t)fs->cant_bloques_datos * (uint32_t)configSTOR->tam_bloque;
    if (largo_hex % 2 != 0 || largo_hex / 2 > 20 || largo_hex / 2 > capacidad) {
        printf("ERROR datos invalidos o WRITE supera 20 bytes\n");
        return;
    }

    uint8_t* datos = NULL;
    uint32_t tamanio = 0;
    if (!decodificar_hex(texto_hex, &datos, &tamanio)) {
        printf("ERROR datos hexadecimales invalidos\n");
        return;
    }
    uint32_t cantidad_bloques = tamanio == 0 ? 0 : (uint32_t)(((uint64_t)tamanio + configSTOR->tam_bloque - 1) / configSTOR->tam_bloque);
    uint8_t* buffer_bloque = cantidad_bloques ? calloc((size_t)configSTOR->tam_bloque, 1) : NULL;
    if (cantidad_bloques && buffer_bloque == NULL) {
        free(datos);
        printf("ERROR sin memoria para escritura\n");
        return;
    }

    pthread_mutex_lock(&fs->mutex_fs);
    t_directorio_entry* entrada = buscar_archivo(nombre);
    bool existente = entrada != NULL;
    if (!existente) {
        t_directorio_entry* directorio = get_tabla_directorio();
        uint32_t total = cant_max_entradas_directorio();
        for (uint32_t i = 0; i < total; i++) {
            if (!directorio[i].estado) {
                entrada = &directorio[i];
                break;
            }
        }
    }
    if (entrada == NULL) {
        pthread_mutex_unlock(&fs->mutex_fs);
        free(buffer_bloque);
        free(datos);
        log_error(loggerSTOR, "## ERROR - Directorio lleno al intentar guardar: %s", nombre);
        printf("ERROR directorio lleno\n");
        return;
    }

    uint32_t bloque_anterior = existente ? entrada->primer_bloque : FAT_ENTRY_FREE;
    uint32_t tamanio_anterior = existente ? entrada->tamanio : 0;
    t_list* bloques_anteriores = (existente && tamanio_anterior > 0) ? fat_obtener_cadena(bloque_anterior) : list_create();
    uint32_t cantidad_anterior = (uint32_t)list_size(bloques_anteriores);
    uint32_t cantidad_extra = cantidad_bloques > cantidad_anterior ? cantidad_bloques - cantidad_anterior : 0;
    t_list* bloques_extra = fat_reservar_cadena(cantidad_extra);
    if (bloques_extra == NULL) {
        pthread_mutex_unlock(&fs->mutex_fs);
        list_destroy_and_destroy_elements(bloques_anteriores, free);
        free(buffer_bloque);
        free(datos);
        log_error(loggerSTOR, "## ERROR - Falta de espacio en FAT al intentar guardar: %s", nombre);
        printf("ERROR sin bloques de datos disponibles\n");
        return;
    }

    uint32_t copiados = 0;
    for (uint32_t i = 0; i < cantidad_bloques; i++) {
        memset(buffer_bloque, 0, (size_t)configSTOR->tam_bloque);
        uint32_t cantidad = tamanio - copiados;
        if (cantidad > (uint32_t)configSTOR->tam_bloque) cantidad = (uint32_t)configSTOR->tam_bloque;
        memcpy(buffer_bloque, datos + copiados, cantidad);
        uint32_t nro_bloque = i < cantidad_anterior
            ? *(uint32_t*)list_get(bloques_anteriores, i)
            : *(uint32_t*)list_get(bloques_extra, i - cantidad_anterior);
        escribir_bloque(nro_bloque, buffer_bloque);
        copiados += cantidad;
    }
    free(buffer_bloque);

    if (cantidad_bloques == 0 && cantidad_anterior > 0) {
        fat_liberar_cadena(bloque_anterior);
    } else if (cantidad_bloques < cantidad_anterior) {
        uint32_t ultimo_conservado = *(uint32_t*)list_get(bloques_anteriores, cantidad_bloques - 1);
        uint32_t primer_liberado = *(uint32_t*)list_get(bloques_anteriores, cantidad_bloques);
        fat_asignar_siguiente(ultimo_conservado, FAT_ENTRY_EOF);
        fat_liberar_cadena(primer_liberado);
    } else if (cantidad_bloques > cantidad_anterior && cantidad_anterior > 0) {
        uint32_t ultimo_anterior = *(uint32_t*)list_get(bloques_anteriores, cantidad_anterior - 1);
        uint32_t primer_extra = *(uint32_t*)list_get(bloques_extra, 0);
        fat_asignar_siguiente(ultimo_anterior, primer_extra);
    }

    memset(entrada, 0, sizeof(*entrada));
    entrada->estado = 1;
    memcpy(entrada->nombre, nombre, strlen(nombre) + 1);
    entrada->tamanio = tamanio;
    if (cantidad_bloques == 0) entrada->primer_bloque = FAT_ENTRY_FREE;
    else if (cantidad_anterior > 0) entrada->primer_bloque = bloque_anterior;
    else entrada->primer_bloque = *(uint32_t*)list_get(bloques_extra, 0);

    bool persistido = msync(fs->memoria_mapeada, fs->tamanio_total, MS_SYNC) != -1;
    if (!persistido) log_error(loggerSTOR, "No se pudo persistir WRITE de %s", nombre);

    pthread_mutex_unlock(&fs->mutex_fs);
    list_destroy_and_destroy_elements(bloques_extra, free);
    list_destroy_and_destroy_elements(bloques_anteriores, free);
    free(datos);
    if (persistido) printf("OK WRITE %s %u\n", nombre, tamanio);
    else printf("ERROR no se pudo persistir WRITE de %s\n", nombre);
}
static void comando_cat(const char* nombre, const char* texto_tamanio) {
    uint32_t tamanio = 0;
    if (nombre == NULL || texto_tamanio == NULL || !parsear_tamanio(texto_tamanio, &tamanio)) {
        printf("ERROR argumentos CAT invalidos\n");
        return;
    }

    pthread_mutex_lock(&fs->mutex_fs);
    t_directorio_entry* entrada = buscar_archivo(nombre);
    if (entrada == NULL || tamanio > entrada->tamanio) {
        pthread_mutex_unlock(&fs->mutex_fs);
        printf("ERROR archivo inexistente o tamanio invalido\n");
        return;
    }

    t_list* bloques = entrada->tamanio ? fat_obtener_cadena(entrada->primer_bloque) : list_create();
    printf("CAT %s", nombre);
    uint32_t impresos = 0;
    for (int i = 0; i < list_size(bloques) && impresos < tamanio; i++) {
        uint8_t* contenido = malloc((size_t)configSTOR->tam_bloque);
        if (contenido == NULL) {
            list_destroy_and_destroy_elements(bloques, free);
            pthread_mutex_unlock(&fs->mutex_fs);
            printf("\nERROR sin memoria para lectura\n");
            return;
        }
        uint32_t nro_bloque = *(uint32_t*)list_get(bloques, i);
        leer_bloque(nro_bloque, contenido);
        uint32_t cantidad = tamanio - impresos;
        if (cantidad > (uint32_t)configSTOR->tam_bloque) cantidad = (uint32_t)configSTOR->tam_bloque;
        for (uint32_t j = 0; j < cantidad; j++) printf(" %02X", contenido[j]);
        impresos += cantidad;
        free(contenido);
    }
    list_destroy_and_destroy_elements(bloques, free);
    pthread_mutex_unlock(&fs->mutex_fs);
    if (impresos != tamanio) printf("\nERROR cadena FAT incompleta\n");
    else printf("\n");
}

static void comando_rm(const char* nombre) {
    if (nombre == NULL) {
        printf("ERROR falta nombre para RM\n");
        return;
    }

    pthread_mutex_lock(&fs->mutex_fs);
    t_directorio_entry* entrada = buscar_archivo(nombre);
    if (entrada == NULL) {
        pthread_mutex_unlock(&fs->mutex_fs);
        printf("ERROR archivo inexistente\n");
        return;
    }
    if (entrada->tamanio > 0) fat_liberar_cadena(entrada->primer_bloque);
    memset(entrada, 0, sizeof(*entrada));
    bool persistido = msync(fs->memoria_mapeada, fs->tamanio_total, MS_SYNC) != -1;
    if (!persistido) log_error(loggerSTOR, "No se pudo persistir RM de %s", nombre);
    pthread_mutex_unlock(&fs->mutex_fs);
    if (persistido) printf("OK RM %s\n", nombre);
    else printf("ERROR no se pudo persistir RM de %s\n", nombre);
}

static void procesar_comando(char* linea) {
    char* save = NULL;
    char* comando = strtok_r(linea, " \t\r\n", &save);
    if (comando == NULL) return;
    char* arg1 = strtok_r(NULL, " \t\r\n", &save);
    char* arg2 = strtok_r(NULL, " \t\r\n", &save);
    char* arg3 = strtok_r(NULL, " \t\r\n", &save);

    if (strcmp(comando, "INFO") == 0 && arg1 == NULL) comando_info();
    else if (strcmp(comando, "LS") == 0 && arg1 == NULL) comando_ls();
    else if (strcmp(comando, "WRITE") == 0 && arg1 != NULL && arg2 != NULL && arg3 == NULL) comando_write(arg1, arg2);
    else if (strcmp(comando, "CAT") == 0 && arg1 != NULL && arg2 != NULL && arg3 == NULL) comando_cat(arg1, arg2);
    else if (strcmp(comando, "RM") == 0 && arg1 != NULL && arg2 == NULL) comando_rm(arg1);
    else printf("ERROR comando o argumentos invalidos\n");
    fflush(stdout);
}

void* hilo_consola_storage(void* arg) {
    (void)arg;
    char* linea = NULL;
    size_t capacidad = 0;
    while (getline(&linea, &capacidad, stdin) != -1) {
        procesar_comando(linea);
    }
    free(linea);
    return NULL;
}
