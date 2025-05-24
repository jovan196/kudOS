#include "header/fs_test.h"
#include "header/kprintf.h"
#include "header/stdlib/string.h"
#include "header/filesystem/ext2.h"

// Define the buffer here to avoid multiple definition errors
uint8_t _fs_test_buf[FS_TEST_BUF_BLOCKS * BLOCK_SIZE];

uint32_t parse_uint(const char *s) {
    uint32_t v = 0;
    while (*s >= '0' && *s <= '9') {
        v = v * 10 + (*s - '0');
        s++;
    }
    return v;
}

void fs_test_write(const char *name, uint32_t size) {
    struct EXT2DriverRequest req;
    req.parent_inode = 1;                       // root directory
    req.name = (char*)name;
    req.name_len = (uint8_t)strlen(name);
    req.buf = _fs_test_buf;                     // use static buffer
    memset(_fs_test_buf, 0, size);
    req.buffer_size = size;
    int8_t res = write(&req);
    if (res == 0)
        printf("fs_test: wrote %u bytes to /%s OK\n", size, name);
    else
        printf("fs_test: write error %d\n", res);
}

void fs_test_read(const char *name) {
    // first lookup inode via read_directory
    struct EXT2DriverRequest req = {0};
    req.buf = &_fs_test_buf; // reuse buffer for simplicity
    // set up for directory lookup
    req.name = (char*)name;
    req.name_len = (uint8_t)strlen(name);
    req.parent_inode = 1;
    if (read_directory(&req) != 0) {
        printf("fs_test: file /%s not found\n", name);
        return;
    }
    // now read file
    struct EXT2DriverRequest r2;
    r2.parent_inode = 1;
    r2.name = (char*)name;
    r2.name_len = (uint8_t)strlen(name);
    r2.buf = _fs_test_buf;
    r2.buffer_size = BLOCK_SIZE * FS_TEST_BUF_BLOCKS;
    int8_t r = read(r2);
    if (r == 0)
        printf("fs_test: read %u bytes OK\n", r2.buffer_size);
    else
        printf("fs_test: read error %d\n", r);
}