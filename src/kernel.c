#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "header/cpu/gdt.h"
#include "header/kernel-entrypoint.h"
#include "header/framebuffer.h"
#include "header/cpu/idt.h"
#include "header/interrupt.h"
#include "header/keyboard.h"
#include "header/kprintf.h"
#include "header/utility.h"
#include "header/shell.h"
#include "header/dma.h"
#include "header/pci_hotplug.h"
#include "header/forensic.h"
#include "header/memory.h"
#include "header/fs_cache.h"
#include "header/stdlib/string.h"
#include "header/filesystem/ext2.h"
#include "header/paging.h"
#include "header/process.h"
#include "header/syscall.h"
#include "header/port.h"
#include "header/mutex.h"
#include "header/scheduler.h"

// Include embedded user shell binary
#include "user/shell_user_binary.h"

#define KERNEL_STACK_SIZE 8192
extern uint8_t kernel_stack[];

extern void keyboard_isr_asm(void);
extern struct GDTR _gdt_gdtr;

bool mem_ready = false;
volatile int logo_display_active = 1;

// Memory map entry for testing
static memory_map_entry_t memory_map[] = {
    {0x00000000, 0x0009FC00, MEMORY_TYPE_USABLE, 0},
    {0x00100000, 0x07EFF000, MEMORY_TYPE_USABLE, 0},
    {0x07F00000, 0x00080000, MEMORY_TYPE_RESERVED, 0},
    {0xFEE00000, 0x00001000, MEMORY_TYPE_RESERVED, 0},
    {0xFFFC0000, 0x00040000, MEMORY_TYPE_RESERVED, 0}
};

// The keyboard_isr() function is already defined in keyboard.c
// It already handles logo_display_active properly

// Clean keyboard ISR without debug spam
void clean_keyboard_isr(void) {
    // Read scancode
    uint8_t scancode = inb(0x60);
    
    // Handle logo transition
    if (scancode < 0x80 && logo_display_active) {
        logo_display_active = 0;
    }
    
    // Convert scancode to character
    if (scancode < 0x80) {  // Key press only
        char c = 0;
        
        // Complete character mapping
        switch(scancode) {
            // Letters
            case 0x1E: c = 'a'; break;
            case 0x30: c = 'b'; break;
            case 0x2E: c = 'c'; break;
            case 0x20: c = 'd'; break;
            case 0x12: c = 'e'; break;
            case 0x21: c = 'f'; break;
            case 0x22: c = 'g'; break;
            case 0x23: c = 'h'; break;
            case 0x17: c = 'i'; break;
            case 0x24: c = 'j'; break;
            case 0x25: c = 'k'; break;
            case 0x26: c = 'l'; break;
            case 0x32: c = 'm'; break;
            case 0x31: c = 'n'; break;
            case 0x18: c = 'o'; break;
            case 0x19: c = 'p'; break;
            case 0x10: c = 'q'; break;
            case 0x13: c = 'r'; break;
            case 0x1F: c = 's'; break;
            case 0x14: c = 't'; break;
            case 0x16: c = 'u'; break;
            case 0x2F: c = 'v'; break;
            case 0x11: c = 'w'; break;
            case 0x2D: c = 'x'; break;
            case 0x15: c = 'y'; break;
            case 0x2C: c = 'z'; break;
            
            // Numbers
            case 0x02: c = '1'; break;
            case 0x03: c = '2'; break;
            case 0x04: c = '3'; break;
            case 0x05: c = '4'; break;
            case 0x06: c = '5'; break;
            case 0x07: c = '6'; break;
            case 0x08: c = '7'; break;
            case 0x09: c = '8'; break;
            case 0x0A: c = '9'; break;
            case 0x0B: c = '0'; break;
            
            // Special keys
            case 0x39: c = ' '; break;   // spacebar
            case 0x1C: c = '\n'; break; // enter
            case 0x0E: c = '\b'; break; // backspace
            case 0x0F: c = '\t'; break; // tab
            
            // Punctuation
            case 0x0C: c = '-'; break;  // minus
            case 0x0D: c = '='; break;  // equals
            case 0x1A: c = '['; break;  // left bracket
            case 0x1B: c = ']'; break;  // right bracket
            case 0x27: c = ';'; break;  // semicolon
            case 0x28: c = '\''; break; // apostrophe
            case 0x29: c = '`'; break;  // grave accent
            case 0x2B: c = '\\'; break; // backslash
            case 0x33: c = ','; break;  // comma
            case 0x34: c = '.'; break;  // period
            case 0x35: c = '/'; break;  // slash
        }
        
        if (c != 0) {
            // Store in keyboard buffer if shell is waiting
            if (keyboard_state.keyboard_input_on) {
                keyboard_state.keyboard_buffer = c;
                keyboard_state.buffer_ready = true;
                keyboard_state.keyboard_input_on = false;
            } else {
                // Direct output when not buffering
                if (c == '\b') {
                    handle_backspace();
                } else if (c == '\n') {
                    printf("\n");
                } else {
                    kputchar(c);
                }
            }
        }
    }
    
    // Send EOI to PIC
    outb(0x20, 0x20);
}

void launch_user_shell(void) {
    printf("\nInitializing process management...\n");
    process_init();
    
    printf("Initializing syscall interface...\n");
    syscall_init();
    
    printf("Creating user shell process...\n");
    process_t* shell_proc = process_create("user_shell");
    if (!shell_proc) {
        printf("Failed to create shell process!\n");
        while(1) __asm__ volatile("hlt");
    }
    
    printf("Loading user shell ELF binary...\n");
    if (process_load_elf(shell_proc, (void*)shell_user_elf) != 0) {
        printf("Failed to load user shell ELF!\n");
        while(1) __asm__ volatile("hlt");
    }
    
    printf("Launching user shell in Ring 3...\n");
    printf("=== SWITCHING TO USER MODE ===\n\n");
    
    process_launch_user(shell_proc);
    
    printf("ERROR: Returned from user mode!\n");
    while(1) __asm__ volatile("hlt");
}

void initialize_hardware_components(void) {
    if (!mem_ready) {
        printf("\nInitializing memory management...\n");
        memory_init(memory_map, sizeof(memory_map) / sizeof(memory_map[0]));
        mem_ready = true;
    }
    
    clear_display();
    printf("OS-2025-kudos: Initializing hardware components\n");
    printf("================================================\n");

    printf("\nInitializing DMA controllers...\n");
    dma_init();

    printf("\nInitializing PCI subsystem...\n");
    pci_hotplug_init();
    pci_hotplug_poll();

    printf("\nInitializing filesystem cache...\n");
    fs_cache_init();

    printf("\nHardware initialization complete!\n");
    printf("================================================\n");
}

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
    // Initialize display first
    framebuffer_clear();
    clear_display();
    
    printf("OS-2025-kudos Kernel Boot Process\n");
    printf("==================================\n");
    printf("Step 1: Display initialized\n");
    
    // Initialize GDT
    printf("Step 2: Setting up GDT...\n");
    load_gdt(&_gdt_gdtr);
    printf("Step 3: GDT loaded successfully\n");
    
    // Initialize IDT
    printf("Step 4: Setting up IDT...\n");
    idt_initialize();
    pic_remap();
    printf("Step 5: IDT initialized\n");
    
    // CRITICAL: Set up keyboard interrupt BEFORE enabling interrupts
    printf("Step 5.5: Setting up keyboard interrupt...\n");
    set_interrupt_gate(0x21, keyboard_isr_asm, 0);
    
    // Initialize keyboard mutex
    mutex_init(&keyboard_mutex, "keyboard");
    
    // Enable keyboard controller
    activate_keyboard_interrupt();
    printf("Step 5.5: Keyboard interrupt ready\n");
    
    // Enable interrupts
    __asm__ volatile("sti");
    printf("Step 5.6: Interrupts enabled\n");
    
    // Initialize memory management
    printf("Step 6: Initializing memory management...\n");
    if (!mem_ready) {
        memory_init(memory_map, sizeof(memory_map) / sizeof(memory_map[0]));
        mem_ready = true;
    }
    printf("Step 7: Memory management ready\n");
    
    printf("\n=== KERNEL BOOT SUCCESSFUL ===\n");
    
    // Clear screen and display logo
    framebuffer_clear();
    clear_display();
    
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
    printf("\n");
    printf("                    Welcome to OS-2025-kudos!\n");
    printf("              A modern operating system with syscall support\n");
    printf("\n");
    printf("Press any key to continue...\n");

    // Wait for keypress with timeout
    int timeout = 0;
    while (logo_display_active && timeout < 10000000) {
        __asm__ volatile("hlt");
        timeout++;
    }
    
    // Clear screen and continue
    framebuffer_clear();
    clear_display();
    
    printf("Key detected! Continuing...\n");
    
    printf("OS-2025-kudos Ready!\n");
    printf("====================\n");
    printf("Welcome to the kernel shell.\n");
    printf("Type 'help' for available commands.\n\n");
    
    // Go to shell
    shell_main();
}