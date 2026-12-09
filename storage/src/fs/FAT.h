#ifndef FAT_H_
#define FAT_H_

#include <stdbool.h>
#include <fs/filesystem.h>

// Búsqueda y consulta
uint32_t fat_buscar_bloque_libre(void);
uint32_t fat_contar_bloques_libres(void);
uint32_t fat_obtener_siguiente(uint32_t nro_bloque);
t_list* fat_elegir_bloques(uint32_t cant_bloques, t_list* cadena_vieja);

// Modificación
void fat_asignar_siguiente(uint32_t bloque_actual, uint32_t siguiente_bloque);
void fat_liberar_bloque(uint32_t nro_bloque);

// Operaciones sobre listas completas de bloques
t_list* fat_obtener_cadena(uint32_t primer_bloque);
t_list* fat_reservar_cadena(uint32_t cant_bloques);
void fat_liberar_cadena(uint32_t primer_bloque);

#endif /* FAT_H_ */