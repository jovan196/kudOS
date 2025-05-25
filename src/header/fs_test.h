#ifndef FS_TEST_H
#define FS_TEST_H

#define FS_TEST_BUF_BLOCKS 16
#include "disk.h"

extern uint8_t _fs_test_buf[FS_TEST_BUF_BLOCKS * BLOCK_SIZE];

// parse decimal string → uint32_t
uint32_t parse_uint(const char *s);

void fs_test_write(const char *name, uint32_t size);

void fs_test_read(const char *name);

#endif /* FS_TEST_H */