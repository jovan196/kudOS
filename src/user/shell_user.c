// User-mode shell implementation
#include <stdint.h>
#include <stddef.h>

// User-space system call wrappers
static inline int write(const char *str, size_t len)
{
    int ret;
    __asm__ volatile(
        "movl $100, %%eax\n" // SYS_CONSOLE_WRITE
        "movl %1, %%ebx\n"
        "movl %2, %%ecx\n"
        "int $0x80\n"
        "movl %%eax, %0"
        : "=m"(ret)
        : "m"(str), "m"(len)
        : "eax", "ebx", "ecx");
    return ret;
}

static inline int read_line(char *buf, size_t len)
{
    int ret;
    __asm__ volatile(
        "movl $101, %%eax\n" // SYS_CONSOLE_READ
        "movl %1, %%ebx\n"
        "movl %2, %%ecx\n"
        "int $0x80\n"
        "movl %%eax, %0"
        : "=m"(ret)
        : "m"(buf), "m"(len)
        : "eax", "ebx", "ecx");
    return ret;
}

static inline int clear_screen(void)
{
    int ret;
    __asm__ volatile(
        "movl $106, %%eax\n" // SYS_CLEAR_SCREEN (nomor syscall 106)
        "int $0x80\n"
        "movl %%eax, %0\n"
        : "=m"(ret)
        :
        : "eax");
    return ret;
}

static inline int user_editor(void)
{
    int ret;
    __asm__ volatile(
        "movl $107, %%eax\n" // SYS_USER_EDITOR (nomor syscall 107)
        "int $0x80\n"
        "movl %%eax, %0\n"
        : "=m"(ret)
        :
        : "eax");
    return ret;
}

static inline int fs_test_write_user(const char *name, size_t size)
{
    int ret;
    __asm__ volatile(
        "movl $108, %%eax\n" // SYS_FS_TEST_WRITE
        "movl %1, %%ebx\n"
        "movl %2, %%ecx\n"
        "int $0x80\n"
        "movl %%eax, %0\n"
        : "=m"(ret)
        : "m"(name), "m"(size)
        : "eax", "ebx", "ecx");
    return ret;
}

static inline int fs_test_read_user(const char *name)
{
    int ret;
    __asm__ volatile(
        "movl $109, %%eax\n" // SYS_FS_TEST_READ
        "movl %1, %%ebx\n"
        "int $0x80\n"
        "movl %%eax, %0\n"
        : "=m"(ret)
        : "m"(name)
        : "eax", "ebx");
    return ret;
}

static inline int fs_test_delete_user(const char *name)
{
    int ret;
    __asm__ volatile(
        "movl $110, %%eax\n" // SYS_FS_TEST_DELETE
        "movl %1, %%ebx\n"
        "int $0x80\n"
        "movl %%eax, %0\n"
        : "=m"(ret)
        : "m"(name)
        : "eax", "ebx");
    return ret;
}

// Simple string functions for user space
static inline void exit(int status)
{
    __asm__ volatile(
        "movl $1, %%eax\n" // SYS_EXIT
        "movl %0, %%ebx\n"
        "int $0x80"
        :
        : "m"(status)
        : "eax", "ebx");
}

void *memset(void *s, int c, size_t n)
{
    uint8_t *buf = (uint8_t *)s;
    for (size_t i = 0; i < n; i++)
        buf[i] = (uint8_t)c;
    return s;
}

void *memcpy(void *restrict dest, const void *restrict src, size_t n)
{
    uint8_t *dstbuf = (uint8_t *)dest;
    const uint8_t *srcbuf = (const uint8_t *)src;
    for (size_t i = 0; i < n; i++)
        dstbuf[i] = srcbuf[i];
    return dstbuf;
}

int memcmp(const void *s1, const void *s2, size_t n)
{
    const uint8_t *buf1 = (const uint8_t *)s1;
    const uint8_t *buf2 = (const uint8_t *)s2;
    for (size_t i = 0; i < n; i++)
    {
        if (buf1[i] < buf2[i])
            return -1;
        else if (buf1[i] > buf2[i])
            return 1;
    }

    return 0;
}

static size_t strlen(const char *str)
{
    size_t len = 0;
    while (str[len])
        len++;
    return len;
}

static int strcmp(const char *s1, const char *s2)
{
    while (*s1 && *s1 == *s2)
    {
        s1++;
        s2++;
    }
    return *s1 - *s2;
}

static int strncmp(const char *s1, const char *s2, size_t n)
{
    for (size_t i = 0; i < n; i++)
    {
        if (s1[i] != s2[i] || !s1[i] || !s2[i])
            return (unsigned char)s1[i] - (unsigned char)s2[i];
    }
    return 0;
}

static void print(const char *str)
{
    write(str, strlen(str));
}

// User-mode shell entry point
void _start(void)
{
    char buffer[256];

    print("\n");
    print("User-mode shell started!\n");
    print("Running in Ring 3 (User Mode)\n");
    print("Type 'help' for available commands\n\n");

    while (1)
    {
        print("user@kudOS> ");

        int len = read_line(buffer, sizeof(buffer));
        if (len <= 0)
            continue;

        // Remove newline
        if (buffer[len - 1] == '\n')
        {
            buffer[len - 1] = '\0';
        }

        // Process commands
        if (strcmp(buffer, "help") == 0)
        {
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
            print("  exec clock                  - Run the clock user program\n");
            print("  exit                        - Exit shell\n");
            print("  crash                       - Page fault (trying to access kernel memory)\n");
        }
        else if (strcmp(buffer, "hello") == 0)
        {
            print("Hello from user mode!\n");
        }
        else if (strcmp(buffer, "uname") == 0)
        {
            print("kudOS v1.0 - User Mode Shell\n");
            print("Developed by Jovandra, Nelson, Jonathan, Natalia, Amira\n");
        }
        else if (memcmp(buffer, "print ", 6) == 0)
        {
            // Print user message
            char *msg = buffer + 6;
            if (strlen(msg) > 0)
            {
                print(msg);
                print("\n");
            }
            else
            {
                print("Usage: print <message>\n");
            }
        }
        else if (strcmp(buffer, "clear") == 0)
        {
            clear_screen();
        }
        else if (strcmp(buffer, "edit") == 0)
        {
            user_editor();
        }
        else if (memcmp(buffer, "fs_test write ", 14) == 0)
        {
            // parse "fs_test write <name> <size>"
            char *p = buffer + 14;
            char *name = p;
            while (*p && *p != ' ')
                p++;
            if (*p == ' ')
            {
                *p++ = '\0';
                size_t sz = 0;
                // parse integer
                for (; *p >= '0' && *p <= '9'; p++)
                {
                    sz = sz * 10 + (*p - '0');
                }
                print("\n");
                fs_test_write_user(name, sz);
            }
            else
            {
                print("Usage: fs_test write <name> <size>\n");
            }
        }
        else if (memcmp(buffer, "fs_test read ", 13) == 0)
        {
            char *name = buffer + 13;
            print("\n");
            fs_test_read_user(name);
        }
        else if (memcmp(buffer, "fs_test delete ", 15) == 0)
        {
            char *name = buffer + 15;
            print("\n");
            fs_test_delete_user(name);
        }
        else if (strcmp(buffer, "exit") == 0)
        {
            print("Exiting user shell...\n");
            exit(0);
        }
        else if (strcmp(buffer, "crash") == 0)
        {
            print("Attempting to access kernel memory...\n");
            // Try to access kernel memory (will cause page fault)
            *((int *)0xC0000000) = 42;
        }
        else if (strncmp(buffer, "exec ", 5) == 0)
        {
            char *filename = buffer + 5;
            while (*filename == ' ')
                filename++; // Lewati spasi tambahan
            if (strlen(filename) > 0)
            {
                __asm__ volatile(
                    "movl $111, %%eax\n" // SYS_EXEC
                    "movl %0, %%ebx\n"
                    "int $0x80\n"
                    :
                    : "r"(filename)
                    : "eax", "ebx");
            }
            else
            {
                write("Usage: exec <program>\n", 24);
            }
        }
        else if (buffer[0] != '\0')
        {
            print("Unknown command: ");
            print(buffer);
            print("\n");
            print("Type 'help' for available commands\n");
        }
    }
}