#include "header/utility.h"
#include "header/kprintf.h"
#include <stddef.h>
#include <stdint.h>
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
int strncmp(const char *s1, const char *s2, size_t n) {
    while (n-- > 0) {
        if (*s1 != *s2) {
            return (unsigned char)*s1 - (unsigned char)*s2;
        }
        if (*s1 == '\0') {
            return 0;
        }
        s1++;
        s2++;
    }
    return 0;
}