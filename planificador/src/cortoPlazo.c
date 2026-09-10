#include "cortoPlazo.h"

// Ejecuta cuando el quantum expira
static void quantum_expirado(t_core* core);


// Hilo del temporizador: duerme el quantum y luego ejecuta la expiración si sigue activo - desaloja de cpu
static void* timer_quantum_thread(void* arg) ;

//se llama al enviar un proceso a esa CPU
static void iniciar_timer_quantum(t_core* core, int quantum_ms);

//cuando el proceso termina antes del quantum - no se elimina el quantum sino que desactiva la alert al cumplirse el quantum
void cancelar_timer_quantum(t_core* core);

void* hilo_planificador_corto_plazo(void* args);

int identificar_algoritmo_planificacion(char* algoritmo_planificacion);

pthread_t iniciar_hilo_planificador_corto_plazo();

t_core* obtener_core_por_id(int id);

bool enviar_interrupcion(int identificador_cpu, int motivo);

t_core* obtener_core_libre();

int cantidad_colas (t_list* algoritmos_colas);

void encolar_en_ready(t_pcb* pcb);

void encolar_en_ready_al_principio(t_pcb* pcb);

// Busca (sin remover) un pcb por pid en EXEC o en la(s) cola(s) de Ready.
// Devuelve NULL si no está en ninguna (ej: bloqueado esperando otro mutex, en SLEEP, en NEW, o ya no existe)
t_pcb* buscar_pcb_activo(int pid);

// Cambia la prioridad efectiva de un pcb y, si está físicamente sentado en una cola
// de Multinivel, lo reubica a la cola correspondiente. Si está en EXEC, solo actualiza el campo.
void reubicar_por_prioridad(t_pcb* pcb, int nueva_prioridad_efectiva);

t_core* buscar_core_menor_prioridad();

void evaluar_desalojo_prioridad_ready(t_pcb* nuevo);

// Evalúa si un pcb que acaba de bajar su prioridad efectiva (ej. al liberar un mutex y recuperar su prioridad original) debería ceder la CPU a algún 
// proceso ya esperando en una cola de mejor prioridad. A diferencia de evaluar_desalojo_prioridad (que compara un PCB nuevo contra el peor CPU ocupado),
// acá el PCB que "empeoró" ya está en EXEC, así que hay que ver si sigue mereciendo quedarse.
void evaluar_desalojo_por_baja_prioridad_exec(t_pcb* pcb_bajado);