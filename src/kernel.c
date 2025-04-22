#include <stdint.h>
#include <stdbool.h>
#include "header/cpu/gdt.h"
#include "header/kernel-entrypoint.h"
#include "header/framebuffer.h"
#include "header/cpu/idt.h"
#include "header/interrupt.h"
#include "header/keyboard.h"
#include "header/kprintf.h"
#include "header/utility.h"

extern void keyboard_isr_asm(void); 
extern struct GDTR _gdt_gdtr;

void kernel_setup_register_test(void) {
    uint32_t a;
    uint32_t volatile b = 0x0000BABE;
    __asm__("mov $0xCAFE0000, %0" : "=r"(a));
    while (true)
        b += 1;
}

void kernel_setup_gdt_test(void) {
    load_gdt(&_gdt_gdtr);
    while (true);
}

void kernel_setup(void) {
    framebuffer_clear();

    // Display kudOS ASCII Art Logo with basic ASCII
    printf("\n\n");
    printf("    k   k  u   u  d d    OO   SSSS \n");
    printf("    k  k   u   u  d  d  O  O  S    \n");
    printf("    kkk    u   u  d   d O  O   SSS \n");
    printf("    k  k   u   u  d  d  O  O      S\n");
    printf("    k   k   uuu   ddd    OO   SSSS \n");
    printf("\n         OS-2025 Edition\n\n");

    // Wait for 15 seconds to show the logo
    delay_ms(15000);
    
    // Clear screen for keyboard input
    clear_screen();
    
    // Set up cursor position
    framebuffer_set_cursor(0, 0);
    printf("Ketikkan sesuatu (SHIFT dan CAPS LOCK disupport): ");

    // Initialize interrupt handling
    idt_initialize();                                 
    set_interrupt_gate(0x21, keyboard_isr_asm, 0);    
    pic_remap();                                     
    activate_keyboard_interrupt();                    
    __asm__ volatile("sti");                        

    while (true);
}

