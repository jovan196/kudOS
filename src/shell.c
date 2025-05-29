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

// Shell state management
static volatile bool shell_running = true;
static volatile bool keyboard_ready = false;

// Improved keyboard handling with timeout
static bool wait_for_keyboard_safe(uint32_t timeout_ms)
{
    uint32_t timeout_counter = 0;
    const uint32_t timeout_limit = timeout_ms * 1000; // Rough timing

    keyboard_state_activate();

    while (keyboard_state.keyboard_input_on && timeout_counter < timeout_limit)
    {
        timeout_counter++;

        // Small delay every 1000 iterations
        if (timeout_counter % 1000 == 0)
        {
            for (volatile int i = 0; i < 100; i++)
            {
                // Short delay
            }
        }
    }

    return timeout_counter < timeout_limit;
}

// Safe character input with timeout
static char get_char_safe(void)
{
    if (!wait_for_keyboard_safe(100))
    { // 100ms timeout
        return 0;
    }

    char c;
    get_keyboard_buffer(&c);
    return c;
}

// Simple in-kernel text editor; ESC to exit
void shell_editor(void)
{
    char c;
    clear_display();
    kprintf("=== kudOS Text Editor ===\n");
    kprintf("Type your text below. Press ESC to exit.\n");
    kprintf("-------------------------------------\n");

    uint32_t char_count = 0;
    const uint32_t MAX_CHARS = 4000; // Prevent buffer overflow

    while (shell_running && char_count < MAX_CHARS)
    {
        c = get_char_safe();

        if (c == 0)
        {
            // No input, continue
            continue;
        }
        else if (c == 27)
        { // ESC key
            break;
        }
        else if (c == '\r' || c == '\n')
        {
            kputchar('\n');
            char_count++;
        }
        else if (c == '\b')
        {
            if (char_count > 0)
            {
                handle_backspace();
                char_count--;
            }
        }
        else if (c >= 32 && c <= 126)
        { // Printable ASCII
            kputchar(c);
            char_count++;
        }
    }

    kprintf("\n\n=== Editor Session Complete ===\n");
    kprintf("Characters typed: %u\n", char_count);
    kprintf("Press any key to return to shell...\n");

    // Wait for any key
    while (get_char_safe() == 0)
    {
        // Wait
    }

    clear_display();
}

// PCI polling with proper limits
static uint32_t pci_poll_counter = 0;
static uint32_t pci_poll_interval = 50000000; // Poll very rarely

#define SYSCALL_EXEC 111 // Harus sama dengan definisi syscall_exec di syscall_handler

// syscall wrapper untuk usermode
int syscall(int num, int arg1, int arg2)
{
    int ret;
    __asm__ volatile(
        "int $0x80"
        : "=a"(ret)
        : "a"(num), "b"(arg1), "c"(arg2)
        : "memory");
    return ret;
}

void exec(const char *filename)
{
    syscall(SYSCALL_EXEC, (int)filename, 0);
}

void shell_main(void)
{
    char buf[128];

    // Initialize shell
    shell_running = true;
    clear_display();

    kprintf("=======================================================\n");
    kprintf("    Welcome to kudOS - Advanced Operating System\n");
    kprintf("         Kernel Mode Interactive Shell\n");
    kprintf("=======================================================\n");
    kprintf("System Features:\n");
    kprintf("• Process Management & Scheduling\n");
    kprintf("• Memory Management with Paging\n");
    kprintf("• EXT2 Filesystem Support\n");
    kprintf("• PCI Device Management\n");
    kprintf("• Advanced Debugging Tools\n");
    kprintf("=======================================================\n");
    kprintf("Type 'help' for available commands\n\n");

    uint32_t command_count = 0;

    while (shell_running)
    {
        // Show scrollback status and command counter
        if (!is_in_scrollback_mode())
        {
            kprintf("kudOS[%u]> ", command_count);

            int pos = 0;
            char c;
            bool input_complete = false;
            uint32_t input_timeout = 0;
            const uint32_t MAX_INPUT_TIMEOUT = 1000000;

            // Input loop with better error handling
            while (!input_complete && input_timeout < MAX_INPUT_TIMEOUT)
            {
                // PCI polling (very infrequent)
                pci_poll_counter++;
                if (pci_poll_counter >= pci_poll_interval)
                {
                    pci_poll_counter = 0;
                    pci_hotplug_poll_silent();
                }

                c = get_char_safe();
                input_timeout++;

                // Check for scrollback mode entry
                if (is_in_scrollback_mode())
                {
                    pos = 0;
                    break;
                }

                if (c == 0)
                {
                    // No input, continue waiting
                    continue;
                }

                if (c == '\r' || c == '\n')
                {
                    kprintf("\n");
                    input_complete = true;
                }
                else if (c == '\b')
                {
                    if (pos > 0)
                    {
                        pos--;
                        handle_backspace();
                    }
                }
                else if (c >= 32 && c <= 126 && pos < 126)
                { // Printable ASCII + buffer safety
                    buf[pos++] = c;
                    kputchar(c);
                }

                // Reset timeout on successful input
                if (c != 0)
                {
                    input_timeout = 0;
                }
            }

            // Handle input timeout
            if (input_timeout >= MAX_INPUT_TIMEOUT)
            {
                kprintf("\n[Timeout] No input received\n");
                continue;
            }

            // Skip command processing if in scrollback mode
            if (is_in_scrollback_mode())
            {
                continue;
            }

            buf[pos] = '\0';
            command_count++;

            // Command processing
            if (pos == 0)
            {
                // Empty command
                continue;
            }
            else if (strcmp(buf, "help") == 0)
            {
                kprintf("\n=== kudOS Command Reference ===\n");
                kprintf("System Commands:\n");
                kprintf("  help                    - Show this help\n");
                kprintf("  clear                   - Clear screen\n");
                kprintf("  restart                 - Restart system\n");
                kprintf("  status                  - Show system status\n");
                kprintf("  version                 - Show OS version\n");
                kprintf("\nHardware Commands:\n");
                kprintf("  pci                     - Scan PCI devices\n");
                kprintf("  memtest                 - Test memory subsystem\n");
                kprintf("\nFilesystem Commands:\n");
                kprintf("  fs_test write <n> <size> - Write test file\n");
                kprintf("  fs_test read <name>      - Read test file\n");
                kprintf("  fs_test delete <name>    - Delete test file\n");
                kprintf("  delete <filename>        - Delete specific file\n");
                kprintf("\nAdvanced Tests:\n");
                kprintf("  test_delete             - Comprehensive delete test\n");
                kprintf("  simple_delete           - Simple delete test\n");
                kprintf("  debug_fs                - Debug filesystem state\n");
                kprintf("  test_comprehensive      - Run all tests\n");
                kprintf("\nUtilities:\n");
                kprintf("  edit                    - Text editor\n");
                kprintf("  exit                    - Exit shell (debug)\n");
                kprintf("\nNavigation:\n");
                kprintf("  ↑/↓ arrows             - Scroll history\n");
                kprintf("  Page Up/Down           - Scroll 10 lines\n");
                kprintf("================================\n");
            }
            else if (strcmp(buf, "clear") == 0)
            {
                clear_display();
            }
            else if (strcmp(buf, "status") == 0)
            {
                kprintf("\n=== System Status ===\n");
                kprintf("OS: kudOS v1.0\n");
                kprintf("Mode: Kernel Shell\n");
                kprintf("Commands executed: %u\n", command_count);
                kprintf("Shell state: %s\n", shell_running ? "Running" : "Stopping");
                kprintf("PCI poll counter: %u\n", pci_poll_counter);
                kprintf("====================\n");
            }
            else if (strcmp(buf, "version") == 0)
            {
                kprintf("\n=== kudOS Version Information ===\n");
                kprintf("OS: kudOS v1.0 - Advanced Operating System\n");
                kprintf("Architecture: x86-32\n");
                kprintf("Features: Process Management, Memory Paging, EXT2 FS\n");
                kprintf("Developed by: Jovandra, Nelson, Jonathan, Natalia, Amira\n");
                kprintf("Build: Production Release\n");
                kprintf("================================\n");
            }
            else if (strcmp(buf, "pci") == 0)
            {
                kprintf("\n=== PCI Device Scan ===\n");
                for (int i = 0; i < _device_count; i++)
                {
                    print_pci_device(&_devices[i]);
                }
                kprintf("Total devices found: %d\n", _device_count);
                kprintf("======================\n");
            }
            else if (strcmp(buf, "restart") == 0)
            {
                kprintf("System restart initiated...\n");
                kprintf("Goodbye!\n");
                // Small delay before restart
                for (volatile int i = 0; i < 5000000; i++)
                {
                    // Delay
                }
                out(0x64, 0xFE);
            }
            else if (strcmp(buf, "exit") == 0)
            {
                kprintf("Exiting shell... (debug mode)\n");
                shell_running = false;
                break;
            }
            else if (strcmp(buf, "edit") == 0)
            {
                shell_editor();
            }
            else if (strcmp(buf, "memtest") == 0)
            {
                kprintf("Running memory tests...\n");
                run_memory_tests();
            }
            else if (strcmp(buf, "test_delete") == 0)
            {
                kprintf("Running comprehensive delete tests...\n");
                test_delete_operations();
            }
            else if (strcmp(buf, "debug_fs") == 0)
            {
                kprintf("Debugging filesystem state...\n");
                debug_filesystem_state();
            }
            else if (strcmp(buf, "test_comprehensive") == 0)
            {
                kprintf("Running comprehensive test suite...\n");
                comprehensive_delete_test();
            }
            else if (strcmp(buf, "simple_delete") == 0)
            {
                kprintf("Running simple delete test...\n");
                simple_delete_test();
            }
            else if (memcmp(buf, "delete ", 7) == 0)
            {
                char *filename = buf + 7;
                if (strlen(filename) > 0)
                {
                    kprintf("Deleting file: %s\n", filename);
                    fs_test_delete(filename, false);
                }
                else
                {
                    kprintf("Usage: delete <filename>\n");
                }
            }
            else if (memcmp(buf, "fs_test ", 8) == 0)
            {
                char *p = buf + 8;
                char *cmd = p;

                // Parse command
                while (*p && *p != ' ')
                    p++;
                if (*p == ' ')
                {
                    *p = '\0';
                    p++;
                }
                char *name = p;
                while (*p && *p != ' ')
                    p++;
                uint32_t size = 0;
                if (*p == ' ')
                {
                    *p = '\0';
                    p++;
                    size = parse_uint(p);
                }

                if (strcmp(cmd, "write") == 0 && size > 0)
                {
                    kprintf("Writing test file: %s (size: %u)\n", name, size);
                    fs_test_write(name, size);
                }
                else if (strcmp(cmd, "read") == 0)
                {
                    kprintf("Reading test file: %s\n", name);
                    fs_test_read(name);
                }
                else if (strcmp(cmd, "delete") == 0)
                {
                    kprintf("Deleting test file: %s\n", name);
                    fs_test_delete(name, false);
                }
                else
                {
                    kprintf("Usage: fs_test write <name> <size> | fs_test read <name> | fs_test delete <name>\n");
                }
            }
            else if (strncmp(buf, "exec ", 5) == 0)
            {
                char *filename = buf + 5;
                while (*filename == ' ')
                    filename++; // Trim spasi

                if (strlen(filename) > 0)
                {
                    kprintf("Executing user program: %s\n", filename);
                    exec(filename);
                }
                else
                {
                    kprintf("Usage: exec <program>\n");
                }
            }
            else
            {
                kprintf("Unknown command: '%s'\n", buf);
                kprintf("Type 'help' for available commands\n");
            }
        }
        else
        {
            // Scrollback mode handling
            wait_for_keyboard_safe(50); // 50ms wait

            if (!is_in_scrollback_mode())
            {
                kprintf("kudOS[%u]> ", command_count);
            }
        }
    }

    kprintf("\n=== Shell Terminated ===\n");
    kprintf("Thank you for using kudOS!\n");
}