#ifndef JOURNAL_H_
#define JOURNAL_H_

#include <utilsStorage/configStorage.h>

void iniciar_journal(void);
void destruir_journal(void);

uint32_t journal_iniciar_asiento(void);
void journal_commitear_asiento(uint32_t id_asiento);
void journal_marcar_applied(uint32_t id_asiento);

void journal_registrar_op_dir(uint32_t id_asiento, uint32_t idx_dir, const char* nombre, uint32_t tamanio, uint32_t primer_bloque);
void journal_registrar_op_fat(uint32_t id_asiento, uint32_t nro_entrada, uint32_t valor);
void journal_registrar_op_write(uint32_t id_asiento, uint32_t nro_bloque, const void* contenido, size_t tamanio);

// Conversor de bytes a string hexadecimal para los bloques
void bytes_a_hex(const void* src, size_t len, char* dst);

#endif /* JOURNAL_H_ */