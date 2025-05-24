#ifndef _SYSCALL_H
#define _SYSCALL_H

#include <stdint.h>
#include <sys/types.h>

#define SYS_WRITE    0
#define SYS_READ     1
#define SYS_OPEN     2
#define SYS_CLOSE    3
#define SYS_EXEC     4
#define SYS_EXIT     5

// Prototypes di kernel-side
int32_t sys_write(int fd, const void *buf, uint32_t len);
int32_t sys_read (int fd,       void *buf, uint32_t len);
int     sys_open (const char *path, int flags);
int     sys_close(int fd);
int     sys_exec (const char *path, char *const argv[]);
void    sys_exit (int code);

// Dispatcher INT 0x80 di assembly / C
void syscall_dispatcher(...);

#endif