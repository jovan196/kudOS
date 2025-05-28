// User-mode shell implementation
#include <stdint.h>
#include <stddef.h>

// User-space system call wrappers
static inline int write(const char* str, size_t len) {
    int ret;
    __asm__ volatile(
        "movl $100, %%eax\n"    // SYS_CONSOLE_WRITE
        "movl %1, %%ebx\n"
        "movl %2, %%ecx\n"
        "int $0x80\n"
        "movl %%eax, %0"
        : "=m"(ret)
        : "m"(str), "m"(len)
        : "eax", "ebx", "ecx"
    );
    return ret;
}

static inline int read_line(char* buf, size_t len) {
    int ret;
    __asm__ volatile(
        "movl $101, %%eax\n"    // SYS_CONSOLE_READ
        "movl %1, %%ebx\n"
        "movl %2, %%ecx\n"
        "int $0x80\n"
        "movl %%eax, %0"
        : "=m"(ret)
        : "m"(buf), "m"(len)
        : "eax", "ebx", "ecx"
    );
    return ret;
}

static inline int clear_screen(void) {
    int ret;
    __asm__ volatile(
        "movl $106, %%eax\n"    // SYS_CLEAR_SCREEN (nomor syscall 106)
        "int $0x80\n"
        "movl %%eax, %0\n"
        : "=m"(ret)
        :
        : "eax"
    );
    return ret;
}

static inline int user_editor(void) {
    int ret;
    __asm__ volatile(
        "movl $107, %%eax\n"    // SYS_USER_EDITOR (nomor syscall 107)
        "int $0x80\n"
        "movl %%eax, %0\n"
        : "=m"(ret)
        :
        : "eax"
    );
    return ret;
}

static inline void exit(int status) {
    __asm__ volatile(
        "movl $1, %%eax\n"      // SYS_EXIT
        "movl %0, %%ebx\n"
        "int $0x80"
        :
        : "m"(status)
        : "eax", "ebx"
    );
}

// Simple string functions for user space
static size_t strlen(const char* str) {
    size_t len = 0;
    while (str[len]) len++;
    return len;
}

static int strcmp(const char* s1, const char* s2) {
    while (*s1 && *s1 == *s2) {
        s1++;
        s2++;
    }
    return *s1 - *s2;
}

static void print(const char* str) {
    write(str, strlen(str));
}

// User-mode shell entry point
void _start(void) {
    char buffer[256];
    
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
            print("  help     - Show this help\n");
            print("  hello    - Print hello message\n");
            print("  uname    - Show system info\n");
            print("  clear    - Membersihkan buffer layar\n");
            print("  edit   - Open text editor (from kernel)\n");
            print("  exit     - Exit shell\n");
            print("  crash    - Cause page fault (demo)\n");
        }
        else if (strcmp(buffer, "hello") == 0) {
            print("Hello from user mode!\n");
        }
        else if (strcmp(buffer, "uname") == 0) {
            print("kudOS 1.0 - User Mode Shell\n");
        }
        else if (strcmp(buffer, "clear") == 0) {
            clear_screen();
        }
        else if (strcmp(buffer, "edit") == 0) {
            user_editor();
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
        }
    }
}