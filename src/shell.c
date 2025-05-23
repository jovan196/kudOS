#include <stdint.h>
#include <stdbool.h>
#include "header/shell.h"
#include "header/keyboard.h"
#include "header/kprintf.h"
#include "header/framebuffer.h"
#include "header/stdlib/string.h"
#include "header/portio.h"
#include "header/pci_hotplug.h"
#include "header/memory_test.h"

// Simple in-kernel text editor; ESC to exit
static void shell_editor(void) {
    char c;
    clear_display();
    printf("Ketikkan sesuatu (tekan tombol ESC untuk keluar): ");
    while (true) {
        keyboard_state_activate();
        while (keyboard_state.keyboard_input_on);
        get_keyboard_buffer(&c);
        if (c == 27) { // ESC key
            clear_display();
            return;
        } else if (c == '\r' || c == '\n') {
            kputchar('\n');
        } else if (c == '\b') {
            handle_backspace();
        } else {
            kputchar(c);
        }
    }
}

// PCI polling variables
static uint32_t pci_poll_counter = 0;
static uint32_t pci_poll_interval = 10000000; // Poll every ~10 seconds

void shell_main(void) {
    char buf[128];
    while (true) {
        // Only show prompt when not in scrollback mode
        if (!is_in_scrollback_mode()) {
            printf("kudOS> ");
            int pos = 0;
            char c;
            do {
                // Increment poll counter while waiting for input
                pci_poll_counter++;
                
                // Check if it's time to poll for PCI devices (do this rarely)
                if (pci_poll_counter >= pci_poll_interval) {
                    // Reset counter
                    pci_poll_counter = 0;
                    
                    // Poll for PCI devices silently (without printing anything)
                    pci_hotplug_poll_silent();
                }
                
                keyboard_state_activate();
                while (keyboard_state.keyboard_input_on);
                get_keyboard_buffer(&c);
                
                // If we entered scrollback mode, break input loop
                if (is_in_scrollback_mode()) {
                    pos = 0; // Reset input buffer
                    break;
                }
                
                if (c == '\r' || c == '\n') {
                    printf("\n");
                    break;
                } else if (c == '\b') {
                    if (pos > 0) {
                        pos--;
                        handle_backspace();
                    }
                } else {
                    buf[pos++] = c;
                    kputchar(c);
                }
            } while (1);
            
            // If we're in scrollback mode, skip command processing
            if (is_in_scrollback_mode()) {
                continue;
            }
            
            buf[pos] = '\0';
            
            // Simple command handling
            if (strcmp(buf, "help") == 0) {
                printf("Perintah tersedia: help, clear, edit, restart, pci, memtest\n");
                printf("help : menampilkan daftar perintah\n");
                printf("clear : membersihkan buffer layar\n");
                printf("edit : membuka text editor\n");
                printf("restart : restart sistem\n");
                printf("pci : scan dan tampilkan perangkat PCI\n");
                printf("memtest : test memori dan DMA\n");
                printf("\nNavigasi: \n");
                printf("↑/↓ : scroll sejarah terminal\n");
                printf("Page Up/Down : scroll 10 baris sekaligus\n");
            } else if (strcmp(buf, "clear") == 0) {
                clear_display();
            } else if (strcmp(buf, "pci") == 0) {
                printf("Current PCI devices:\n");
                
                // Show current device list from cache
                for (int i = 0; i < _device_count; i++) {
                    print_pci_device(&_devices[i]);
                }
                
                printf("\nPCI scan complete.\n");
            } else if (strcmp(buf, "restart") == 0) {
                printf("Restarting...\n");
                // Reset via keyboard controller
                out(0x64, 0xFE);
            } else if (strcmp(buf, "edit") == 0) {
                shell_editor();
            } else if (strcmp(buf, "memtest") == 0) {
                run_memory_tests();
            } else if (pos > 0) {
                printf("Perintah tidak diketahui: %s\n", buf);
                printf("Ketik 'help' untuk menampilkan daftar perintah\n");
            }
        } else {
            // We're in scrollback mode - just wait for input events
            // which will be handled by the keyboard ISR
            keyboard_state_activate();
            while (keyboard_state.keyboard_input_on);
            
            // Check if we've exited scrollback mode
            if (!is_in_scrollback_mode()) {
                // Redraw prompt
                printf("kudOS> ");
            }
        }
    }
}
