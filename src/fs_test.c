#include "header/fs_test.h"
#include "header/kprintf.h"
#include "header/stdlib/string.h"
#include "header/filesystem/ext2.h"
#include "user/clock_user_binary.h"

// Define the buffer here to avoid multiple definition errors
uint8_t _fs_test_buf[FS_TEST_BUF_BLOCKS * BLOCK_SIZE];

uint32_t parse_uint(const char *s)
{
    uint32_t v = 0;
    while (*s >= '0' && *s <= '9')
    {
        v = v * 10 + (*s - '0');
        s++;
    }
    return v;
}

void fs_test_write(const char *name, uint32_t size)
{
    kprintf("=== FS_TEST_WRITE DEBUG ===\n");

    // PERBAIKAN: Alokasikan buffer secara static untuk menghindari masalah stack
    static uint8_t write_buffer[FS_TEST_BUF_BLOCKS * BLOCK_SIZE];

    // Clear buffer
    memset(write_buffer, 0, sizeof(write_buffer));

    // Fill dengan 'A'
    for (uint32_t i = 0; i < size; i++)
    {
        write_buffer[i] = 'A'; // Atau 0x41
    }

    // Verifikasi buffer
    kprintf("Buffer check before write:\n");
    kprintf("  Address: %p\n", write_buffer);
    kprintf("  First 8 bytes: ");
    for (uint32_t i = 0; i < 8 && i < size; i++)
    {
        kprintf("%02x ", write_buffer[i]);
    }
    kprintf("\n");
    kprintf("  As string: \"");
    for (uint32_t i = 0; i < 8 && i < size; i++)
    {
        kprintf("%c", write_buffer[i]);
    }
    kprintf("\"\n");

    // Buat request
    struct EXT2DriverRequest req;
    req.parent_inode = 1;
    req.name = (char *)name;
    req.name_len = (uint8_t)strlen(name);
    req.is_directory = false;
    req.buf = write_buffer; // Gunakan buffer static
    req.buffer_size = size;

    kprintf("Calling write()...\n");
    int8_t res = write(&req);
    kprintf("Write result: %d\n", res);

    if (res == 0)
    {
        kprintf("Write successful!\n");
    }
    else
    {
        kprintf("Write failed with error %d\n", res);
    }

    kprintf("=== FS_TEST_WRITE DEBUG END ===\n");
}

void fs_test_read(const char *name)
{
    kprintf("=== FS_TEST_READ DEBUG ===\n");

    // Clear buffer untuk memastikan tidak ada data lama
    memset(_fs_test_buf, 0, sizeof(_fs_test_buf));

    struct EXT2DriverRequest req = {0};
    req.buf = _fs_test_buf;
    req.name = (char *)name;
    req.name_len = (uint8_t)strlen(name);
    req.parent_inode = 1;
    req.buffer_size = BLOCK_SIZE * FS_TEST_BUF_BLOCKS;

    kprintf("READ: Attempting to read file '%s'\n", name);
    kprintf("READ: Buffer address = %p, buffer_size = %u\n", req.buf, req.buffer_size);

    int8_t r = read(req);
    if (r == 0)
    {
        kprintf("fs_test: read file /%s OK\n", name);

        // Debug: tampilkan buffer dalam format hex dan char
        kprintf("Buffer contents (hex): ");
        for (uint32_t i = 0; i < 16 && i < req.buffer_size; i++)
        {
            kprintf("%02x ", ((uint8_t *)req.buf)[i]);
        }
        kprintf("\n");

        kprintf("Buffer contents (char): ");
        for (uint32_t i = 0; i < 16 && i < req.buffer_size; i++)
        {
            uint8_t byte = ((uint8_t *)req.buf)[i];
            if (byte >= 32 && byte <= 126)
            { // printable ASCII
                kprintf("%c", byte);
            }
            else
            {
                kprintf(".");
            }
        }
        kprintf("\n");

        // Tampilkan lebih banyak data untuk debugging
        kprintf("First 64 bytes as characters: ");
        for (uint32_t i = 0; i < 64 && i < req.buffer_size; i++)
        {
            uint8_t byte = ((uint8_t *)req.buf)[i];
            if (byte >= 32 && byte <= 126)
            {
                kprintf("%c", byte);
            }
            else
            {
                kprintf(".");
            }
        }
        kprintf("\n");
    }
    else
    {
        kprintf("fs_test: read error %d", r);
        switch (r)
        {
        case 1:
            kprintf(" (not a regular file)");
            break;
        case 2:
            kprintf(" (buffer too small)");
            break;
        case 3:
            kprintf(" (file not found)");
            break;
        case 4:
            kprintf(" (parent not directory)");
            break;
        default:
            kprintf(" (unknown error)");
            break;
        }
        kprintf("\n");
    }

    kprintf("=== FS_TEST_READ DEBUG END ===\n");
}

void fs_test_delete(const char *name, bool is_directory)
{
    kprintf("=== FS_TEST_DELETE DEBUG ===\n");
    kprintf("DEBUG: Attempting to delete %s (is_directory=%s)\n",
            name, is_directory ? "true" : "false");

    struct EXT2DriverRequest req;
    req.parent_inode = 1;
    req.name = (char *)name;
    req.name_len = (uint8_t)strlen(name);
    req.is_directory = is_directory;
    req.buf = NULL;
    req.buffer_size = 0;

    kprintf("DEBUG: Request setup - parent_inode=%u, name=%s, name_len=%u\n",
            req.parent_inode, req.name, req.name_len);

    int8_t res = delete(req);
    kprintf("DEBUG: Delete result = %d\n", res);

    if (res == 0)
        kprintf("fs_test: deleted %s /%s OK\n",
                is_directory ? "directory" : "file", name);
    else
    {
        kprintf("fs_test: delete error %d", res);
        switch (res)
        {
        case 1:
            kprintf(" (wrong file type or type mismatch)");
            break;
        case 2:
            kprintf(" (file not found)");
            break;
        case 3:
            kprintf(" (invalid parent inode)");
            break;
        default:
            kprintf(" (unknown error)");
            break;
        }
        kprintf("\n");
    }

    kprintf("=== FS_TEST_DELETE DEBUG END ===\n");
}

void debug_parent_inode()
{
    kprintf("=== DEBUG PARENT INODE ===\n");

    // Test dengan berbagai parent inode
    for (uint32_t parent = 1; parent <= 3; parent++)
    {
        kprintf("\nTrying parent_inode = %u\n", parent);

        struct EXT2DriverRequest req;
        req.parent_inode = parent;
        req.name = (char *)"test.txt";
        req.name_len = 8;
        req.buf = _fs_test_buf;
        memset(_fs_test_buf, 'A', 32);
        req.buffer_size = 32;
        req.is_directory = false;

        int8_t res = write(&req);
        kprintf("Write result with parent %u: %d\n", parent, res);

        if (res == 0)
        {
            kprintf("SUCCESS with parent_inode = %u\n", parent);

            // Test delete dengan parent yang sama
            req.buf = NULL;
            req.buffer_size = 0;
            req.is_directory = false;

            int8_t del_res = delete(req);
            kprintf("Delete result: %d\n", del_res);
            break;
        }
    }
}

void simple_delete_test()
{
    kprintf("\n=== SIMPLE DELETE TEST ===\n");

    // Test dengan inode yang berbeda
    kprintf("Testing with parent_inode = 1...\n");
    fs_test_write("simple.txt", 64);
    fs_test_delete("simple.txt", false);

    kprintf("=== SIMPLE DELETE TEST DONE ===\n");
}

void comprehensive_delete_test(void)
{
    kprintf("\n=== COMPREHENSIVE DELETE TEST ===\n");

    // Test 1: Create and delete a file
    kprintf("\n--- Test 1: Create and Delete File ---\n");
    fs_test_write("testfile1.txt", 64);
    fs_test_delete("testfile1.txt", false);

    // Test 2: Create multiple files and delete them
    kprintf("\n--- Test 2: Create and Delete Multiple Files ---\n");
    fs_test_write("file1.txt", 32);
    fs_test_write("file2.txt", 64);
    fs_test_write("file3.txt", 128);
    fs_test_delete("file1.txt", false);
    fs_test_delete("file2.txt", false);
    fs_test_delete("file3.txt", false);

    // Test 3: Attempt to delete a non-existent file
    kprintf("\n--- Test 3: Delete Non-existent File ---\n");
    fs_test_delete("nonexistent.txt", false);

    kprintf("\n=== END COMPREHENSIVE DELETE TEST ===\n");
}

void debug_filesystem_state(void)
{
    kprintf("\n=== DEBUG FILESYSTEM STATE ===\n");

    // Debug superblock - read from disk first
    struct EXT2Superblock sb;
    struct EXT2BlockGroupDescriptorTable bg;

    (void)read_blocks(&sb, 1, 1);
    (void)read_blocks(&bg, 2, 1);

    kprintf("Superblock:\n");
    kprintf("  Total inodes: %u\n", sb.s_inodes_count);
    kprintf("  Total blocks: %u\n", sb.s_blocks_count);
    kprintf("  Free blocks: %u\n", sb.s_free_blocks_count);
    kprintf("  Free inodes: %u\n", sb.s_free_inodes_count);
    kprintf("  Magic: 0x%x\n", sb.s_magic);

    // Debug block group descriptor table
    kprintf("\nBlock Group Descriptor Table:\n");
    kprintf("  Block Group 0:\n");
    kprintf("    Block bitmap: %u\n", bg.table[0].bg_block_bitmap);
    kprintf("    Inode bitmap: %u\n", bg.table[0].bg_inode_bitmap);
    kprintf("    Inode table: %u\n", bg.table[0].bg_inode_table);
    kprintf("    Free blocks: %u\n", bg.table[0].bg_free_blocks_count);
    kprintf("    Free inodes: %u\n", bg.table[0].bg_free_inodes_count);
    kprintf("    Used dirs: %u\n", bg.table[0].bg_used_dirs_count);

    kprintf("\n=== END DEBUG FILESYSTEM STATE ===\n");
}

void test_delete_operations()
{
    kprintf("\n=== TESTING DELETE OPERATIONS ===\n");

    // Test 1: Create file then delete it
    kprintf("\n--- Test 1: Create and Delete File ---\n");
    fs_test_write("deleteme.txt", 100);
    fs_test_delete("deleteme.txt", false);

    // Test 2: Try to delete non-existing file
    kprintf("\n--- Test 2: Delete Non-existing File ---\n");
    fs_test_delete("nonexist.txt", false);

    kprintf("\n=== DELETE TEST COMPLETED ===\n");
}
void test_buffer_simple()
{
    kprintf("\n=== SIMPLE WRITE TEST ===\n");

    // Test 1: Basic buffer test
    kprintf("Test 1: Basic buffer operations\n");
    _fs_test_buf[0] = 0x41;
    _fs_test_buf[1] = 0x41;
    _fs_test_buf[2] = 0x41;
    _fs_test_buf[3] = 0x41;

    kprintf("Manual set result: %02x %02x %02x %02x\n",
            _fs_test_buf[0], _fs_test_buf[1], _fs_test_buf[2], _fs_test_buf[3]);

    // Test 2: memset test
    kprintf("Test 2: memset operations\n");
    memset(_fs_test_buf, 0x41, 8);
    kprintf("After memset: %02x %02x %02x %02x %02x %02x %02x %02x\n",
            _fs_test_buf[0], _fs_test_buf[1], _fs_test_buf[2], _fs_test_buf[3],
            _fs_test_buf[4], _fs_test_buf[5], _fs_test_buf[6], _fs_test_buf[7]);

    kprintf("=== SIMPLE WRITE TEST END ===\n");
}

void embed_clock()
{
    struct EXT2DriverRequest clock_req = {
        .buf = clock_user_elf,
        .name = "clock",
        .name_len = 5,
        .parent_inode = 0,
        .buffer_size = clock_user_elf_len,
        .is_directory = false};
    write(&clock_req);
}
