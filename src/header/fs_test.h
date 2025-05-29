#ifndef FS_TEST_H
#define FS_TEST_H

#include <stdint.h>
#include <stdbool.h>

#define FS_TEST_BUF_BLOCKS 16

extern uint8_t _fs_test_buf[FS_TEST_BUF_BLOCKS * 512];

uint32_t parse_uint(const char *s);
void fs_test_write(const char *name, uint32_t size);
void fs_test_read(const char *name);
void fs_test_delete(const char *name, bool is_directory);
void test_delete_operations(void);
void debug_parent_inode(void);
void simple_delete_test(void);
uint32_t parse_uint(const char *s);
void debug_filesystem_state(void);
void comprehensive_delete_test(void);
void test_buffer_simple(void);
void embed_clock(void);

#endif