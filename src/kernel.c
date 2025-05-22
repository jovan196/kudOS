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
#include "header/shell.h"

extern void keyboard_isr_asm(void); 
extern struct GDTR _gdt_gdtr;

// Flag to track if we're in logo display mode
int logo_display_active = 1;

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
    clear_display();
    
    // Cleaner kudOS ASCII logo with proper lowercase 'd'
    printf("                                      ,----..               \n");
    printf("      ,-.                            /   /   \\   .--.--.    \n");
    printf("  ,--/ /|                    ,---,  /   .     : /  /    '.  \n");
    printf(",--. :/ |          ,--,    ,---.'| .   /   ;.  \\  :  /`. /  \n");
    printf(":  : ' /         ,'_ /|    |   | :.   ;   /  ` ;  |  |--`   \n");
    printf("|  '  /     .--. |  | :    |   | |;   |  ; \\ ; |  :  ;_     \n");
    printf("'  |  :   ,'_ /| :  . |  ,--.__| ||   :  | ; | '\\  \\    `.  \n");
    printf("|  |   \\  |  ' | |  . . /   ,'   |.   |  ' ' ' : `----.   \\ \n");
    printf("'  : |. \\ |  | ' |  | |.   '  /  |'   ;  \\; /  | __ \\  \\  | \n");
    printf("|  | ' \\ \\:  | : ;  ; |'   ; |:  | \\   \\  ',  / /  /`--'  / \n");
    printf("'  : |--' '  :  `--'   \\   | '/  '  ;   :    / '--'.     /  \n");
    printf(";  |,'    :  ,      .-./   :    :|   \\   \\ .'    `--'---'   \n");
    printf("'--'       `--`----'    \\   \\  /      `---`                 \n");
    printf("                         `----'                             \n");
    
    printf("\nOS-2025 Edition\n");
    printf("\nPress any key to start\n");
    
    // Initialize interrupt handling
    idt_initialize();                                 
    set_interrupt_gate(0x21, keyboard_isr_asm, 0);    
    pic_remap();                                     
    activate_keyboard_interrupt();                    
    __asm__ volatile("sti");
    
    // Instead of a timer, we'll wait for a keypress in the main loop
    while (logo_display_active) {
        // Wait for keyboard interrupt to change logo_display_active
    }
    
    // No need for cursor positioning and text display here anymore
    // It's now handled in the keyboard ISR
    
    // load_gdt(&_gdt_gdtr);
    // pic_remap();
    // activate_keyboard_interrupt();
    // initialize_idt();
    // framebuffer_clear();
    // framebuffer_set_cursor(0, 0);

    // struct BlockBuffer b;
    // for (int i = 0; i < 512; i++) b.buf[i] = i % 16;
    // write_blocks(&b, 17, 1);

    // Start user mode shell after initial setup
    shell_main();
}

