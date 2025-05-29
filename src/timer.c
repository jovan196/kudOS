#include "timer.h"
#include "process.h"
#include "interrupt.h"
#include "portio.h"
#include "kprintf.h"

static volatile uint32_t tick_count = 0;

void timer_init(void) {
    uint32_t divisor = PIT_FREQUENCY / TIMER_HZ;
    
    // Command byte: Channel 0, Access both bytes, Mode 2 (Rate generator), Binary
    uint8_t command = PIT_SELECT_CHANNEL0 | PIT_ACCESS_BOTH | PIT_MODE_RATE_GEN | PIT_BINARY;
    
    // Send command
    out(PIT_COMMAND, command);
    
    // Send divisor (low byte first, then high byte)
    out(PIT_CHANNEL0, divisor & 0xFF);
    out(PIT_CHANNEL0, (divisor >> 8) & 0xFF);
    
    // Install interrupt handler for IRQ0 (timer)
    set_interrupt_gate(32, (uint32_t)timer_interrupt_handler, 0);
    
    kprintf("Timer initialized: %d Hz (%d ms time slice)\n", TIMER_HZ, 1000/TIMER_HZ);
}

// Assembly wrapper for timer interrupt
extern void timer_interrupt_handler(void);
__asm__(
    ".global timer_interrupt_handler\n"
    "timer_interrupt_handler:\n"
    "    pusha\n"                    // Save all registers
    "    push %ds\n"
    "    push %es\n"
    "    push %fs\n"
    "    push %gs\n"
    "    mov $0x10, %ax\n"          // Load kernel data segment
    "    mov %ax, %ds\n"
    "    mov %ax, %es\n"
    "    mov %ax, %fs\n"
    "    mov %ax, %gs\n"
    "    call timer_handler\n"       // Call C handler
    "    pop %gs\n"
    "    pop %fs\n"
    "    pop %es\n"
    "    pop %ds\n"
    "    popa\n"
    "    iret\n"                     // Return from interrupt
);

void timer_handler(void) {
    tick_count++;
    
    // Send EOI to PIC
    out(0x20, 0x20);
    
    // If scheduler is enabled and we have processes
    if (scheduler.preemption_enabled && scheduler.running_process) {
        // Decrease time slice
        if (scheduler.running_process->time_slice_remaining > 0) {
            scheduler.running_process->time_slice_remaining--;
        }
        
        // Time slice expired? Schedule next process
        if (scheduler.running_process->time_slice_remaining == 0) {
            schedule();  // Preemptive scheduling!
        }
    }
}

uint32_t get_tick_count(void) {
    return tick_count;
}