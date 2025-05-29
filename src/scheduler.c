#include "header/scheduler.h"
#include "header/portio.h"
#include "header/interrupt.h"
#include "header/cpu/idt.h"
#include "header/paging.h"
#include "header/process.h"
#include "header/kprintf.h"

// Timer interrupt definitions sesuai PDF
#define PIT_MAX_FREQUENCY   1193182
#define PIT_TIMER_FREQUENCY 1000
#define PIT_TIMER_COUNTER   (PIT_MAX_FREQUENCY / PIT_TIMER_FREQUENCY)

#define PIT_COMMAND_REGISTER_PIO          0x43
#define PIT_COMMAND_VALUE_BINARY_MODE     0b0
#define PIT_COMMAND_VALUE_OPR_SQUARE_WAVE (0b011 << 1)
#define PIT_COMMAND_VALUE_ACC_LOHIBYTE    (0b11  << 4)
#define PIT_COMMAND_VALUE_CHANNEL         (0b00  << 6)
#define PIT_COMMAND_VALUE (PIT_COMMAND_VALUE_BINARY_MODE | \
                          PIT_COMMAND_VALUE_OPR_SQUARE_WAVE | \
                          PIT_COMMAND_VALUE_ACC_LOHIBYTE | \
                          PIT_COMMAND_VALUE_CHANNEL)

#define PIT_CHANNEL_0_DATA_PIO 0x40

// IRQ Timer
#define IRQ_TIMER 0

// External assembly functions
extern void timer_isr_asm(void);
extern void process_context_switch(void);

// Scheduler state variables
static int _last_idx = -1;

void activate_timer_interrupt(void) {
    __asm__ volatile("cli");
    
    // Setup how often PIT fire
    uint32_t pit_timer_counter_to_fire = PIT_TIMER_COUNTER;
    out(PIT_COMMAND_REGISTER_PIO, PIT_COMMAND_VALUE);
    out(PIT_CHANNEL_0_DATA_PIO, (uint8_t)(pit_timer_counter_to_fire & 0xFF));
    out(PIT_CHANNEL_0_DATA_PIO, (uint8_t)((pit_timer_counter_to_fire >> 8) & 0xFF));

    // Activate the interrupt
    out(PIC1_DATA, in(PIC1_DATA) & ~(1 << IRQ_TIMER));
}

void scheduler_init(void) {
    kprintf("Initializing scheduler...\n");
    
    // Set up timer interrupt handler
    set_interrupt_gate(PIC1_OFFSET + IRQ_TIMER, timer_isr_asm, 0);
    
    // Activate timer interrupt
    activate_timer_interrupt();
    
    kprintf("Scheduler initialized with timer frequency: %d Hz\n", PIT_TIMER_FREQUENCY);
    
    // Enable interrupts
    __asm__ volatile("sti");
}

// Timer interrupt service routine (called from assembly)
void timer_isr(void) {
    // Send PIC ACK - sangat penting sesuai PDF
    pic_ack(IRQ_TIMER);
    
    // Call scheduler to switch process
    scheduler_switch_to_next_process();
}

// Round Robin Scheduling Algorithm implementation
void scheduler_switch_to_next_process(void) {
    int next = -1;
    
    // Round Robin: find next ready process
    for (int i = 1; i <= MAX_PROCESSES; i++) {
        int idx = (_last_idx + i) % MAX_PROCESSES;
        
        // Skip kernel process (index 0)
        if (idx == 0) continue;
        
        process_t *p = process_table[idx];
        if (p && p->state == PROCESS_READY) {
            next = idx;
            break;
        }
    }
    
    // If no ready process found, return (keep current process)
    if (next < 0) {
        return;
    }
    
    // If same process, no need to switch
    if (next == _last_idx) {
        return;
    }
    
    // Context switch protocol
    process_t *prev = current_process;
    process_t *pnext = process_table[next];
    
    // Update process states
    if (prev && prev->state == PROCESS_RUNNING) {
        prev->state = PROCESS_READY;
    }
    pnext->state = PROCESS_RUNNING;
    
    // Update current process
    current_process = pnext;
    _last_idx = next;
    
    // Switch virtual address space (CR3 register)
    paging_switch_physical(pnext->pd_phys_base);
    
    // Perform context switch
    if (!prev || prev->pid == 0) {
        // First time launch to user mode
        process_launch_user(pnext);
    } else {
        // Context switch between processes using assembly
        process_context_switch();
    }
}