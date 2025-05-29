
#ifndef _SCHEDULER_H
#define _SCHEDULER_H

#include "header/interrupt.h"

// Forward declaration to avoid circular includes
struct process;
typedef struct process process_t;

/**
 * Inisialisasi scheduler:
 *  - Pasang IDT entry IRQ0 → timer_isr_asm
 *  - Konfigurasi PIT
 */
void scheduler_init(void);

/**
 * Dipanggil tiap timer tick (IRQ0) setelah PIC ACK.
 * Untuk single‐process test kosong.
 */
void scheduler_switch_to_next_process(void);
void scheduler_add_process(process_t* proc);
void scheduler_remove_process(process_t* proc);
void schedule(void);
void scheduler_yield(void);
void debug_scheduler_state(void);
void show_process_stats(void);

/**
 * C‐handler untuk timer ISR.
 */
void timer_isr(/*struct InterruptFrame* frame*/);

/**
  * assembly context‐switch function
  */
extern void process_context_switch(void);

#endif