#ifndef _SYSCALL_H
#define _SYSCALL_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

// Standard Unix/Linux system call numbers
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
#define SYS_OLDSTAT     18
#define SYS_LSEEK       19
#define SYS_GETPID      20
#define SYS_MOUNT       21
#define SYS_UMOUNT      22
#define SYS_SETUID      23
#define SYS_GETUID      24
#define SYS_STIME       25
#define SYS_PTRACE      26
#define SYS_ALARM       27
#define SYS_OLDFSTAT    28
#define SYS_PAUSE       29
#define SYS_UTIME       30
#define SYS_STTY        31
#define SYS_GTTY        32
#define SYS_ACCESS      33
#define SYS_NICE        34
#define SYS_FTIME       35
#define SYS_SYNC        36
#define SYS_KILL        37
#define SYS_RENAME      38
#define SYS_MKDIR       39
#define SYS_RMDIR       40
#define SYS_DUP         41
#define SYS_PIPE        42
#define SYS_TIMES       43
#define SYS_PROF        44
#define SYS_BRK         45
#define SYS_SETGID      46
#define SYS_GETGID      47
#define SYS_SIGNAL      48
#define SYS_GETEUID     49
#define SYS_GETEGID     50

// Memory management syscalls
#define SYS_MMAP        90
#define SYS_MUNMAP      91
#define SYS_MPROTECT    92
#define SYS_MLOCK       93
#define SYS_MUNLOCK     94

// Custom syscalls for kudOS
#define SYS_CONSOLE_WRITE  100
#define SYS_CONSOLE_READ   101
#define SYS_GET_KEY        102
#define SYS_GET_TIME       103
#define SYS_SLEEP          104
#define SYS_GET_PROCESS_INFO 105

// Forward declarations
struct InterruptFrame;

// System call interface functions
void syscall_init(void);
void syscall_handler(struct InterruptFrame* frame);

// Kernel-side system call implementations
// Standard POSIX-like syscalls
int sys_write(int fd, const void* buf, size_t count);
int sys_read(int fd, void* buf, size_t count);
void sys_exit(int status);
int sys_fork(void);
int sys_execve(const char* filename, char* const argv[], char* const envp[]);
int sys_open(const char* pathname, int flags, int mode);
int sys_close(int fd);
int sys_waitpid(int pid, int* status, int options);
int sys_getpid(void);
int sys_getuid(void);
int sys_setuid(int uid);
int sys_kill(int pid, int sig);
int sys_mkdir(const char* pathname, int mode);
int sys_rmdir(const char* pathname);
int sys_unlink(const char* pathname);
int sys_dup(int oldfd);
int sys_pipe(int pipefd[2]);
int sys_chdir(const char* path);
int sys_access(const char* pathname, int mode);
long sys_lseek(int fd, long offset, int whence);

// Memory management syscalls
void* sys_mmap(void* addr, size_t length, int prot, int flags, int fd, long offset);
int sys_munmap(void* addr, size_t length);
int sys_brk(void* addr);

// Custom kudOS syscalls
int sys_console_write(const char* str, size_t len);
int sys_console_read(char* buf, size_t len);
int sys_get_key(void);
long sys_get_time(void);
int sys_sleep(unsigned int seconds);
int sys_get_process_info(int pid, void* info_buf);

// User-space syscall wrapper functions
// These provide a clean interface for user programs to make system calls

// No arguments
static inline int syscall0(int num) {
    int ret;
    __asm__ volatile(
        "int $0x80"
        : "=a"(ret)
        : "a"(num)
        : "memory"
    );
    return ret;
}

// One argument
static inline int syscall1(int num, uint32_t arg1) {
    int ret;
    __asm__ volatile(
        "int $0x80"
        : "=a"(ret)
        : "a"(num), "b"(arg1)
        : "memory"
    );
    return ret;
}

// Two arguments
static inline int syscall2(int num, uint32_t arg1, uint32_t arg2) {
    int ret;
    __asm__ volatile(
        "int $0x80"
        : "=a"(ret)
        : "a"(num), "b"(arg1), "c"(arg2)
        : "memory"
    );
    return ret;
}

// Three arguments
static inline int syscall3(int num, uint32_t arg1, uint32_t arg2, uint32_t arg3) {
    int ret;
    __asm__ volatile(
        "int $0x80"
        : "=a"(ret)
        : "a"(num), "b"(arg1), "c"(arg2), "d"(arg3)
        : "memory"
    );
    return ret;
}

// Four arguments
static inline int syscall4(int num, uint32_t arg1, uint32_t arg2, uint32_t arg3, uint32_t arg4) {
    int ret;
    __asm__ volatile(
        "int $0x80"
        : "=a"(ret)
        : "a"(num), "b"(arg1), "c"(arg2), "d"(arg3), "S"(arg4)
        : "memory"
    );
    return ret;
}

// Five arguments
static inline int syscall5(int num, uint32_t arg1, uint32_t arg2, uint32_t arg3, uint32_t arg4, uint32_t arg5) {
    int ret;
    __asm__ volatile(
        "int $0x80"
        : "=a"(ret)
        : "a"(num), "b"(arg1), "c"(arg2), "d"(arg3), "S"(arg4), "D"(arg5)
        : "memory"
    );
    return ret;
}

// Convenient wrapper macros for common syscalls
// These can be used by user programs for cleaner code

#define exit(status)                syscall1(SYS_EXIT, status)
#define fork()                      syscall0(SYS_FORK)
#define getpid()                    syscall0(SYS_GETPID)
#define getuid()                    syscall0(SYS_GETUID)
#define write(fd, buf, count)       syscall3(SYS_WRITE, fd, (uint32_t)buf, count)
#define read(fd, buf, count)        syscall3(SYS_READ, fd, (uint32_t)buf, count)
#define open(path, flags, mode)     syscall3(SYS_OPEN, (uint32_t)path, flags, mode)
#define close(fd)                   syscall1(SYS_CLOSE, fd)
#define dup(fd)                     syscall1(SYS_DUP, fd)
#define pipe(fds)                   syscall1(SYS_PIPE, (uint32_t)fds)
#define kill(pid, sig)              syscall2(SYS_KILL, pid, sig)
#define mkdir(path, mode)           syscall2(SYS_MKDIR, (uint32_t)path, mode)
#define rmdir(path)                 syscall1(SYS_RMDIR, (uint32_t)path)
#define unlink(path)                syscall1(SYS_UNLINK, (uint32_t)path)
#define chdir(path)                 syscall1(SYS_CHDIR, (uint32_t)path)
#define access(path, mode)          syscall2(SYS_ACCESS, (uint32_t)path, mode)
#define lseek(fd, offset, whence)   syscall3(SYS_LSEEK, fd, offset, whence)
#define brk(addr)                   syscall1(SYS_BRK, (uint32_t)addr)
#define waitpid(pid, status, opts)  syscall3(SYS_WAITPID, pid, (uint32_t)status, opts)

// Custom kudOS syscalls
#define console_write(str, len)     syscall2(SYS_CONSOLE_WRITE, (uint32_t)str, len)
#define console_read(buf, len)      syscall2(SYS_CONSOLE_READ, (uint32_t)buf, len)
#define get_key()                   syscall0(SYS_GET_KEY)
#define get_time()                  syscall0(SYS_GET_TIME)
#define sleep(seconds)              syscall1(SYS_SLEEP, seconds)
#define get_process_info(pid, buf)  syscall2(SYS_GET_PROCESS_INFO, pid, (uint32_t)buf)

// Error codes (negative return values from syscalls)
#define EPERM           1   // Operation not permitted
#define ENOENT          2   // No such file or directory
#define ESRCH           3   // No such process
#define EINTR           4   // Interrupted system call
#define EIO             5   // I/O error
#define ENXIO           6   // No such device or address
#define E2BIG           7   // Argument list too long
#define ENOEXEC         8   // Exec format error
#define EBADF           9   // Bad file number
#define ECHILD          10  // No child processes
#define EAGAIN          11  // Try again
#define ENOMEM          12  // Out of memory
#define EACCES          13  // Permission denied
#define EFAULT          14  // Bad address
#define ENOTBLK         15  // Block device required
#define EBUSY           16  // Device or resource busy
#define EEXIST          17  // File exists
#define EXDEV           18  // Cross-device link
#define ENODEV          19  // No such device
#define ENOTDIR         20  // Not a directory
#define EISDIR          21  // Is a directory
#define EINVAL          22  // Invalid argument
#define ENFILE          23  // File table overflow
#define EMFILE          24  // Too many open files
#define ENOTTY          25  // Not a typewriter
#define ETXTBSY         26  // Text file busy
#define EFBIG           27  // File too large
#define ENOSPC          28  // No space left on device
#define ESPIPE          29  // Illegal seek
#define EROFS           30  // Read-only file system
#define EMLINK          31  // Too many links
#define EPIPE           32  // Broken pipe
#define EDOM            33  // Math argument out of domain of func
#define ERANGE          34  // Math result not representable

// Helper function to get error string (for debugging)
const char* syscall_error_string(int error_code);

#endif // _SYSCALL_H