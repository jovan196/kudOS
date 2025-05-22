#include <stdint.h>
#include <stdbool.h>
#include "header/shell.h"
#include "header/keyboard.h"
#include "header/kprintf.h"
#include "header/framebuffer.h"
#include "header/stdlib/string.h"
#include "header/portio.h"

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

void shell_main(void) {
    char buf[128];
    while (true) {
        printf("kudOS> ");
        int pos = 0;
        char c;
        do {
            keyboard_state_activate();
            while (keyboard_state.keyboard_input_on);
            get_keyboard_buffer(&c);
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
        buf[pos] = '\0';
        
        // Simple command handling
        if (strcmp(buf, "help") == 0) {
            printf("Perintah tersedia: help, clear, edit, restart\n");
            printf("help : menampilkan daftar perintah\n");
            printf("clear : membersihkan buffer layar\n");
            printf("edit : membuka text editor\n");
            printf("restart : restart sistem\n");
        } else if (strcmp(buf, "clear") == 0) {
            clear_display();
        } else if (strcmp(buf, "restart") == 0) {
            printf("Restarting...\n");
            // Reset via keyboard controller
            out(0x64, 0xFE);
        } else if (strcmp(buf, "edit") == 0) {
            shell_editor();
        } else if (pos > 0) {
            printf("Perintah tidak diketahui: %s\n", buf);
            printf("Ketik 'help' untuk menampilkan daftar perintah\n");
        }
    }
}
