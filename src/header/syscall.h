#ifndef _SYSCALL_H
#define _SYSCALL_H

#include <stdint.h>
#include <stddef.h>

// System call numbers
#define SYS_EXIT        1
#define SYS_FORK        2
#define SYS_READ        3
#define SYS_WRITE       4
#define SYS_OPEN        5
#define SYS_CLOSE       6
#define SYS_WAITPID     7
#define SYS_CREAT       8
#define SYS_LINK        9
#define SYS_UNLINK      10
#define SYS_EXECVE      11
#define SYS_CHDIR       12
#define SYS_TIME        13
#define SYS_MKNOD       14
#define SYS_CHMOD       15
#define SYS_LCHOWN      16
#define SYS_BREAK       17
#define SYS_GETPID      20
#define SYS_MOUNT       21
#define SYS_UMOUNT      22
#define SYS_SETUID      23
#define SYS_GETUID      24
#define SYS_ALARM       27
#define SYS_PAUSE       29
#define SYS_ACCESS      33
#define SYS_NICE        34
#define SYS_SYNC        36
#define SYS_KILL        37
#define SYS_MKDIR       39
#define SYS_RMDIR       40
#define SYS_DUP         41
#define SYS_PIPE        42
#define SYS_TIMES       43
#define SYS_BRK         45

// Memory management syscalls
#define SYS_MMAP        90
#define SYS_MUNMAP      91

// Custom syscalls for our OS
#define SYS_CONSOLE_WRITE  100
#define SYS_CONSOLE_READ   101
#define SYS_GET_KEY        102

#define SYS_CLEAR_SCREEN   106
#define SYS_USER_EDITOR    107

// Custom kudOS syscalls (lanjutan)
#define SYS_FS_TEST_WRITE   108
#define SYS_FS_TEST_READ    109
#define SYS_FS_TEST_DELETE  110

// System call handler
struct InterruptFrame;
void syscall_init(void);
void syscall_handler(struct InterruptFrame* frame);

// Kernel-side system call implementations
int sys_write(int fd, const void* buf, size_t count);
int sys_read(int fd, void* buf, size_t count);
void sys_exit(int status);
int sys_console_write(const char* str, size_t len);
int sys_console_read(char* buf, size_t len);
int sys_get_key(void);
int sys_clear_screen(void);
int sys_user_editor(void);
int sys_fs_test_write(const char *name, size_t size);
int sys_fs_test_read (const char *name);
int sys_fs_test_delete(const char *name);

// User-side system call wrappers (for user programs)
static inline int syscall0(int num) {
    int ret;
    __asm__ volatile("int $0x80" : "=a"(ret) : "a"(num));
    return ret;
}

static inline int syscall1(int num, int arg1) {
    int ret;
    __asm__ volatile("int $0x80" : "=a"(ret) : "a"(num), "b"(arg1));
    return ret;
}

static inline int syscall2(int num, int arg1, int arg2) {
    int ret;
    __asm__ volatile("int $0x80" : "=a"(ret) : "a"(num), "b"(arg1), "c"(arg2));
    return ret;
}

static inline int syscall3(int num, int arg1, int arg2, int arg3) {
    int ret;
    __asm__ volatile("int $0x80" : "=a"(ret) : "a"(num), "b"(arg1), "c"(arg2), "d"(arg3));
    return ret;
}

#endif