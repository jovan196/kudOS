#ifndef _SCHEDULER_H
#define _SCHEDULER_H

#include <stdint.h>
#include <stdbool.h>

// Forward declarations
struct process;
typedef struct process process_t;

// Scheduler queue structure
typedef struct scheduler_queue {
    process_t* head;
    process_t* tail;
    uint32_t count;
} scheduler_queue_t;

// Scheduler functions
void scheduler_init(void);
void scheduler_setup_timer(void);
void scheduler_add_process(process_t* process);
void scheduler_remove_process(process_t* process);
void scheduler_block_process(process_t* process);
void scheduler_unblock_process(process_t* process);
process_t* scheduler_get_next_process(void);
void scheduler_yield(void);
void schedule(void);
void process_switch(process_t* next);
void scheduler_timer_tick(void);
void scheduler_preempt(void);
void scheduler_exit_process(process_t* process);
void scheduler_cleanup_zombie(process_t* process);
void scheduler_print_stats(void);

// External scheduler state
extern volatile bool scheduler_enabled;

// Timer interrupt handler
void timer_interrupt_handler(void);
void timer_interrupt_handler_asm(void);

// PIC constants for timer
#define PIC1_COMMAND 0x20
#define PIC1_DATA    0x21
#define PIC2_COMMAND 0xA0
#define PIC2_DATA    0xA1

#endif
