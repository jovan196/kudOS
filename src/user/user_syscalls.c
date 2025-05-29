#include "user_syscalls.h"

// User-space system call wrappers
int write(const char* str, size_t len) {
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

int read_line(char* buf, size_t len) {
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

int clear_screen(void) {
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

int user_editor(void) {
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

int fs_test_write_user(const char* name, size_t size) {
    int ret;
    __asm__ volatile(
        "movl $108, %%eax\n"    // SYS_FS_TEST_WRITE
        "movl %1, %%ebx\n"
        "movl %2, %%ecx\n"
        "int $0x80\n"
        "movl %%eax, %0\n"
        : "=m"(ret)
        : "m"(name), "m"(size)
        : "eax","ebx","ecx"
    );
    return ret;
}

int fs_test_read_user(const char* name) {
    int ret;
    __asm__ volatile(
        "movl $109, %%eax\n"    // SYS_FS_TEST_READ
        "movl %1, %%ebx\n"
        "int $0x80\n"
        "movl %%eax, %0\n"
        : "=m"(ret)
        : "m"(name)
        : "eax","ebx"
    );
    return ret;
}

int fs_test_delete_user(const char* name) {
    int ret;
    __asm__ volatile(
        "movl $110, %%eax\n"    // SYS_FS_TEST_DELETE
        "movl %1, %%ebx\n"
        "int $0x80\n"
        "movl %%eax, %0\n"
        : "=m"(ret)
        : "m"(name)
        : "eax","ebx"
    );
    return ret;
}

void exit(int status) {
    __asm__ volatile(
        "movl $1, %%eax\n"      // SYS_EXIT
        "movl %0, %%ebx\n"
        "int $0x80"
        :
        : "m"(status)
        : "eax", "ebx"
    );
}