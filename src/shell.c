#include <stdint.h>
#include <stddef.h>
#include "header/shell.h"
#include "header/keyboard.h"
#include "header/kprintf.h"
#include "header/framebuffer.h"
#include "header/stdlib/string.h"
#include "header/portio.h"
#include "header/pci_hotplug.h"
#include "header/memory_test.h"
#include "header/filesystem/ext2.h"
#include "header/fs_test.h"
extern uint8_t _fs_test_buf[];
// ukuran buffer FS test: 16 blok (8 KiB)


// Simple in-kernel text editor; ESC to exit
void shell_editor(void) {
    char c;
    clear_display();
    kprintf("Ketikkan sesuatu (tekan tombol ESC untuk keluar): ");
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
            kprintf("kudOS> ");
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
                    kprintf("\n");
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
            kprintf("Perintah tersedia:\n");
            kprintf("help                    : menampilkan daftar perintah\n");
            kprintf("clear                   : membersihkan buffer layar\n");
            kprintf("edit                    : membuka text editor\n");
            kprintf("restart                 : restart sistem\n");
            kprintf("pci                     : scan dan tampilkan perangkat PCI\n");
            kprintf("memtest                 : test memori dan DMA\n");
            kprintf("\nFilesystem Commands:\n");
            kprintf("fs_test write <name> <size> : tulis file ke filesystem\n");
            kprintf("fs_test read <name>         : baca file dari filesystem\n");
            kprintf("fs_test delete <name>       : hapus file dari filesystem\n");
            kprintf("delete <filename>           : hapus file tertentu\n");
            kprintf("\nDelete Test Commands:\n");
            kprintf("test_delete                 : jalankan comprehensive delete test\n");
            kprintf("simple_delete               : jalankan simple delete test\n");
            kprintf("debug_parent                : debug parent inode info\n");
            kprintf("debug_fs                    : debug filesystem state\n");
            kprintf("test_comprehensive         : jalankan semua test delete\n");
            kprintf("\nNavigasi:\n");
            kprintf("↑/↓           : scroll sejarah terminal\n");
            kprintf("Page Up/Down  : scroll 10 baris sekaligus\n");

            } else if (strcmp(buf, "clear") == 0) {
                clear_display();
            } else if (strcmp(buf, "pci") == 0) {
                kprintf("Current PCI devices:\n");
                
                // Show current device list from cache
                for (int i = 0; i < _device_count; i++) {
                    print_pci_device(&_devices[i]);
                }
                
                kprintf("\nPCI scan complete.\n");
            } else if (strcmp(buf, "restart") == 0) {
                kprintf("Restarting...\n");
                // Reset via keyboard controller
                out(0x64, 0xFE);
            } else if (strcmp(buf, "edit") == 0) {
                shell_editor();
            } else if (strcmp(buf, "memtest") == 0) {
                run_memory_tests();
            } else if (strcmp(buf, "test_delete") == 0) {
                test_delete_operations();
            }else if (strcmp(buf, "debug_fs") == 0) {
            debug_filesystem_state();
            } else if (strcmp(buf, "test_comprehensive") == 0) {
                comprehensive_delete_test();
            } else if (strcmp(buf, "test_buffer") == 0) {
                test_buffer_simple();
            } else if (memcmp(buf, "delete ", 7) == 0) {
                // parse "delete <filename>"
                char *filename = buf + 7;
                if (strlen(filename) > 0) {
                    fs_test_delete(filename, false);
                } else {
                    kprintf("Usage: delete <filename>\n");
                }
            } else if (memcmp(buf, "fs_test ", 8) == 0) {
                // parse "fs_test <cmd> <name> [size]"
                char *p = buf + 8;
                char *cmd = p;
                // find space after cmd
                while (*p && *p != ' ') p++;
                if (*p == ' ') { *p = '\0'; p++; }
                char *name = p;
                // find space after name
                while (*p && *p != ' ') p++;
                uint32_t size = 0;
                if (*p == ' ') {
                    *p = '\0'; p++;
                    size = parse_uint(p);
                }
                if (strcmp(cmd, "write") == 0 && size > 0) {
                    fs_test_write(name, size);
                } else if (strcmp(cmd, "read") == 0) {
                    fs_test_read(name);
                } else if (strcmp(cmd, "delete") == 0) {
                    fs_test_delete(name, false);
                } else {
                    kprintf("Usage: fs_test write <name> <size> | fs_test read <name> | fs_test delete <name>\n");
                }
                } else if (strcmp(buf, "debug_parent") == 0) {
                    debug_parent_inode();
                } else if (strcmp(buf, "simple_delete") == 0) {
                    simple_delete_test();
            } else if (pos > 0) {
                kprintf("Perintah tidak diketahui: %s\n", buf);
                kprintf("Ketik 'help' untuk menampilkan daftar perintah\n");
            }
            
        } else {
            // We're in scrollback mode - just wait for input events
            // which will be handled by the keyboard ISR
            keyboard_state_activate();
            while (keyboard_state.keyboard_input_on);
            
            // Check if we've exited scrollback mode
            if (!is_in_scrollback_mode()) {
                // Redraw prompt
                kprintf("kudOS> ");
            }
        }
    }
}