#ifndef _SYSCALL_H
#define _SYSCALL_H

#include <stdint.h>
#include <stddef.h>

// Type definitions for syscalls
typedef long time_t;
typedef long off_t;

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
#define SYS_MMAP        90
#define SYS_MUNMAP      91
#define SYS_CONSOLE_WRITE  100
#define SYS_CONSOLE_READ   101
#define SYS_GET_KEY        102
#define SYS_CLEAR_SCREEN   106
#define SYS_USER_EDITOR    107
#define SYS_FS_TEST_WRITE   108
#define SYS_FS_TEST_READ    109
#define SYS_FS_TEST_DELETE  110
#define SYS_EXEC           111
#define SYS_PS             112
#define SYS_GET_TIME       113

// Include process.h to get the type definitions
// This avoids duplicate definitions
#include "process.h"

// System call handler
struct InterruptFrame;
void syscall_init(void);
void syscall_handler(struct InterruptFrame* frame);

// Kernel-side system call implementations
int sys_write(int fd, const void* buf, size_t count);
int sys_read(int fd, void* buf, size_t count);
void sys_exit(int status);
int sys_fork(void);
int sys_open(const char* pathname, int flags);
int sys_close(int fd);
int sys_waitpid(int pid, int* status, int options);
int sys_creat(const char* pathname, int mode);
int sys_unlink(const char* pathname);
int sys_execve(const char* filename, char* const argv[], char* const envp[]);
int sys_chdir(const char* path);
int sys_time(time_t* tloc);
int sys_getpid(void);
int sys_kill(int pid);
int sys_mkdir(const char* pathname, int mode);
int sys_rmdir(const char* pathname);
int sys_dup(int oldfd);
int sys_pipe(int pipefd[2]);
void* sys_brk(void* addr);
int sys_getuid(void);
int sys_setuid(int uid);
int sys_alarm(unsigned int seconds);
int sys_pause(void);
int sys_access(const char* pathname, int mode);
int sys_sync(void);
void* sys_mmap(void* addr, size_t length, int prot, int flags, int fd, off_t offset);
int sys_munmap(void* addr, size_t length);
int sys_console_write(const char* str, size_t len);
int sys_console_read(char* buf, size_t len);
int sys_get_key(void);
int sys_clear_screen(void);
int sys_user_editor(void);
int sys_fs_test_write(const char *name, size_t size);
int sys_fs_test_read(const char *name);
int sys_fs_test_delete(const char *name);
int sys_exec(const char* program_name);
int sys_ps(process_info_t* info_array, int max_count);
int sys_get_time(cmos_time_t* time);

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

static inline int syscall4(int num, int arg1, int arg2, int arg3, int arg4) {
    int ret;
    __asm__ volatile("int $0x80" : "=a"(ret) : "a"(num), "b"(arg1), "c"(arg2), "d"(arg3), "S"(arg4));
    return ret;
}

static inline int syscall5(int num, int arg1, int arg2, int arg3, int arg4, int arg5) {
    int ret;
    __asm__ volatile("int $0x80" : "=a"(ret) : "a"(num), "b"(arg1), "c"(arg2), "d"(arg3), "S"(arg4), "D"(arg5));
    return ret;
}

// User-side convenience functions (ONLY for user programs)
#ifdef USER_SPACE

static inline void exit(int status) {
    syscall1(SYS_EXIT, status);
}

static inline int write(int fd, const void* buf, size_t count) {
    return syscall3(SYS_WRITE, fd, (int)buf, count);
}

static inline int read(int fd, void* buf, size_t count) {
    return syscall3(SYS_READ, fd, (int)buf, count);
}

static inline int console_write(const char* str, size_t len) {
    return syscall2(SYS_CONSOLE_WRITE, (int)str, len);
}

static inline int console_read(char* buf, size_t len) {
    return syscall2(SYS_CONSOLE_READ, (int)buf, len);
}

static inline int get_key(void) {
    return syscall0(SYS_GET_KEY);
}

static inline int clear_screen(void) {
    return syscall0(SYS_CLEAR_SCREEN);
}

static inline int user_editor(void) {
    return syscall0(SYS_USER_EDITOR);
}

static inline int fs_test_write(const char* name, size_t size) {
    return syscall2(SYS_FS_TEST_WRITE, (int)name, size);
}

static inline int fs_test_read(const char* name) {
    return syscall1(SYS_FS_TEST_READ, (int)name);
}

static inline int fs_test_delete(const char* name) {
    return syscall1(SYS_FS_TEST_DELETE, (int)name);
}

static inline int exec(const char* program_name) {
    return syscall1(SYS_EXEC, (int)program_name);
}

static inline int kill(int pid) {
    return syscall1(SYS_KILL, pid);
}

static inline int ps(process_info_t* info_array, int max_count) {
    return syscall2(SYS_PS, (int)info_array, max_count);
}

static inline int get_time(cmos_time_t* time) {
    return syscall1(SYS_GET_TIME, (int)time);
}

static inline int getpid(void) {
    return syscall0(SYS_GETPID);
}

static inline int fork(void) {
    return syscall0(SYS_FORK);
}

static inline int waitpid(int pid, int* status, int options) {
    return syscall3(SYS_WAITPID, pid, (int)status, options);
}

static inline int open(const char* pathname, int flags) {
    return syscall2(SYS_OPEN, (int)pathname, flags);
}

static inline int close(int fd) {
    return syscall1(SYS_CLOSE, fd);
}

static inline int creat(const char* pathname, int mode) {
    return syscall2(SYS_CREAT, (int)pathname, mode);
}

static inline int unlink(const char* pathname) {
    return syscall1(SYS_UNLINK, (int)pathname);
}

static inline int chdir(const char* path) {
    return syscall1(SYS_CHDIR, (int)path);
}

static inline int mkdir(const char* pathname, int mode) {
    return syscall2(SYS_MKDIR, (int)pathname, mode);
}

static inline int rmdir(const char* pathname) {
    return syscall1(SYS_RMDIR, (int)pathname);
}

static inline int access(const char* pathname, int mode) {
    return syscall2(SYS_ACCESS, (int)pathname, mode);
}

static inline int sync(void) {
    return syscall0(SYS_SYNC);
}

static inline int getuid(void) {
    return syscall0(SYS_GETUID);
}

static inline int setuid(int uid) {
    return syscall1(SYS_SETUID, uid);
}

static inline int alarm(unsigned int seconds) {
    return syscall1(SYS_ALARM, seconds);
}

static inline int pause(void) {
    return syscall0(SYS_PAUSE);
}

static inline int dup(int oldfd) {
    return syscall1(SYS_DUP, oldfd);
}

static inline int pipe(int pipefd[2]) {
    return syscall1(SYS_PIPE, (int)pipefd);
}

static inline void* mmap(void* addr, size_t length, int prot, int flags, int fd, off_t offset) {
    (void)offset;  // Suppress unused parameter warning
    return (void*)syscall5(SYS_MMAP, (int)addr, length, prot, flags, fd);
}

static inline int munmap(void* addr, size_t length) {
    return syscall2(SYS_MUNMAP, (int)addr, length);
}

static inline void* brk(void* addr) {
    return (void*)syscall1(SYS_BRK, (int)addr);
}

#endif // USER_SPACE

#endif