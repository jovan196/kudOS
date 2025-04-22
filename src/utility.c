#include "header/utility.h"
#include "header/kprintf.h"

// Simple delay - busy waiting
void delay_ms(unsigned int ms) {
    // This value is calibrated for QEMU
    // Real hardware would need different values
    for (unsigned int i = 0; i < ms * 100000; i++) {
        // Busy wait
        __asm__ volatile("nop");
    }
}

// Clear screen by filling with spaces
void clear_screen(void) {
    clear_display();
}
