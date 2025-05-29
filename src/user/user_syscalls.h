#ifndef USER_SYSCALLS_H
#define USER_SYSCALLS_H

#include <stdint.h>
#include <stddef.h>

int write(const char* str, size_t len);
int read_line(char* buf, size_t len);
int clear_screen(void);
int user_editor(void);
int fs_test_write_user(const char* name, size_t size);
int fs_test_read_user(const char* name);
int fs_test_delete_user(const char* name);
void exit(int status);

#endif // USER_SYSCALLS_H
