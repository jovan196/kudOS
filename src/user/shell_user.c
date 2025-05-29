// User-mode shell implementation
#include "user_syscalls.h"
#include "user_utils.h"

// User-mode shell entry point
void _start(void) {
    char buffer[256];
    
    print("\n");
    print("User-mode shell started!\n");
    print("Running in Ring 3 (User Mode)\n");
    print("Type 'help' for available commands\n\n");
    
    while (1) {
        print("user@kudOS> ");
        
        int len = read_line(buffer, sizeof(buffer));
        if (len <= 0) continue;
        
        // Remove newline
        if (buffer[len-1] == '\n') {
            buffer[len-1] = '\0';
        }
        
        // Process commands
        if (strcmp(buffer, "help") == 0) {
            print("Available commands:\n");
            print("  help                        - Show this help\n");
            print("  hello                       - Print hello message\n");
            print("  uname                       - Show system info\n");

            print("  print <message>             - Print a message to the screen buffer\n");
            print("  clear                       - Membersihkan buffer layar\n");
            print("  edit                        - Open text editor (from kernel)\n");

            print("  fs_test write <name> <size> - Write a file to the disk\n");
            print("  fs_test read <name>         - Read a file from the disk\n");
            print("  fs_test delete <name>       - Delete a file from the disk\n");

            print("  exit                        - Exit shell\n");
            print("  crash                       - Page fault (trying to access kernel memory)\n");
        }
        else if (strcmp(buffer, "hello") == 0) {
            print("Hello from user mode!\n");
        }
        else if (strcmp(buffer, "uname") == 0) {
            print("kudOS v1.0 - User Mode Shell\n");
            print("Developed by Jovandra, Nelson, Jonathan, Natalia, Amira\n");
        }
        else if (memcmp(buffer, "print ", 6) == 0) {
            // Print user message
            char *msg = buffer + 6;
            if (strlen(msg) > 0) {
                print(msg);
                print("\n");
            } else {
                print("Usage: print <message>\n");
            }
        }
        else if (strcmp(buffer, "clear") == 0) {
            clear_screen();
        }
        else if (strcmp(buffer, "edit") == 0) {
            user_editor();
        }
        else if (memcmp(buffer, "fs_test write ", 14) == 0) {
            // parse "fs_test write <name> <size>"
            char *p = buffer + 14;
            char *name = p;
            while (*p && *p != ' ') p++;
            if (*p == ' ') {
                *p++ = '\0';
                size_t sz = 0;
                // parse integer
                for (; *p >= '0' && *p <= '9'; p++) {
                    sz = sz * 10 + (*p - '0');
                }
                print("\n");
                fs_test_write_user(name, sz);
            } else {
                print("Usage: fs_test write <name> <size>\n");
            }
        }
        else if (memcmp(buffer, "fs_test read ", 13) == 0) {
            char *name = buffer + 13;
            print("\n");
            fs_test_read_user(name);
        }
        else if (memcmp(buffer, "fs_test delete ", 15) == 0) {
            char *name = buffer + 15;
            print("\n");
            fs_test_delete_user(name);
        }
        else if (strcmp(buffer, "exit") == 0) {
            print("Exiting user shell...\n");
            exit(0);
        }
        else if (strcmp(buffer, "crash") == 0) {
            print("Attempting to access kernel memory...\n");
            // Try to access kernel memory (will cause page fault)
            *((int*)0xC0000000) = 42;
        }
        else if (buffer[0] != '\0') {
            print("Unknown command: ");
            print(buffer);
            print("\n");
            print("Type 'help' for available commands\n");
        }
    }
}