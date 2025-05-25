#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "../header/stdlib/string.h"
#include "../header/filesystem/ext2.h"
#include "../header/kprintf.h"

static struct EXT2Superblock superblock;
static struct EXT2BlockGroupDescriptorTable bgdt;

// Signature filesystem
const uint8_t fs_signature[BLOCK_SIZE] = {
    'C',
    'o',
    'u',
    'r',
    's',
    'e',
    ' ',
    ' ',
    ' ',
    ' ',
    ' ',
    ' ',
    ' ',
    ' ',
    ' ',
    ' ',
    'D',
    'e',
    's',
    'i',
    'g',
    'n',
    'e',
    'd',
    ' ',
    'b',
    'y',
    ' ',
    ' ',
    ' ',
    ' ',
    ' ',
    'L',
    'a',
    'b',
    ' ',
    'S',
    'i',
    's',
    't',
    'e',
    'r',
    ' ',
    'I',
    'T',
    'B',
    ' ',
    ' ',
    'M',
    'a',
    'd',
    'e',
    ' ',
    'w',
    'i',
    't',
    'h',
    ' ',
    '<',
    '3',
    ' ',
    ' ',
    ' ',
    ' ',
    '-',
    '-',
    '-',
    '-',
    '-',
    '-',
    '-',
    '-',
    '-',
    '-',
    '-',
    '2',
    '0',
    '2',
    '5',
    '\n',
    [BLOCK_SIZE - 2] = 'O',
    [BLOCK_SIZE - 1] = 'k',
};

// Mendapatkan pointer ke nama entry direktori
char *get_entry_name(void *entry)
{
    return (char *)((uint8_t *)entry + sizeof(struct EXT2DirectoryEntry));
}

// Mendapatkan entry direktori pada offset tertentu
struct EXT2DirectoryEntry *get_directory_entry(void *ptr, uint32_t offset)
{
    return (struct EXT2DirectoryEntry *)((uint8_t *)ptr + offset);
}

// Mendapatkan entry direktori berikutnya
struct EXT2DirectoryEntry *get_next_directory_entry(struct EXT2DirectoryEntry *entry)
{
    return (struct EXT2DirectoryEntry *)((uint8_t *)entry + entry->rec_len);
}

// Menghitung panjang record entry direktori
uint16_t get_entry_record_len(uint8_t name_len)
{
    uint16_t len = sizeof(struct EXT2DirectoryEntry) + name_len;
    return (len + 3) & ~3;
}

// Mendapatkan offset anak pertama direktori
uint32_t get_dir_first_child_offset(void *ptr)
{
    struct EXT2DirectoryEntry *dot_entry = get_directory_entry(ptr, 0);
    struct EXT2DirectoryEntry *dotdot_entry = get_next_directory_entry(dot_entry);
    return (uint8_t *)get_next_directory_entry(dotdot_entry) - (uint8_t *)ptr;
}

// Mendapatkan index block group dari inode
uint32_t inode_to_bgd(uint32_t inode)
{
    return (inode - 1) / INODES_PER_GROUP;
}

// Mendapatkan index lokal inode dalam block group
uint32_t inode_to_local(uint32_t inode)
{
    return (inode - 1) % INODES_PER_GROUP;
}

void allocate_node_blocks(void *ptr, struct EXT2Inode *node, uint32_t preferred_bgd)
{
    struct EXT2BlockGroupDescriptor *bgd = &bgdt.table[preferred_bgd];
    struct BlockBuffer bitmap;
    (void)read_blocks(&bitmap, bgd->bg_block_bitmap, 1);

    uint32_t blocks_needed = (node->i_blocks + SECTORS_PER_BLOCK - 1) / SECTORS_PER_BLOCK; /* sectors → blocks */
    uint8_t *data = (uint8_t *)ptr;
    uint32_t allocated = 0;
    uint32_t total_blocks = DISK_SPACE / BLOCK_SIZE;

    // Alokasi direct blocks (i_block[0..11])
    for (uint32_t i = 0; i < 12 && allocated < blocks_needed; i++)
    {
        for (uint32_t b = 0; b < total_blocks; b++)
        {
            if (IS_BLOCK_FREE(&bitmap, b))
            {
                // bitmap.buf[b / 8] |= (1 << (b % 8));
                MARK_BLOCK_USED(&bitmap, b);
                node->i_block[i] = b;

                struct BlockBuffer block_buf;
                memset(&block_buf, 0, sizeof(block_buf));
                memcpy(block_buf.buf, data + allocated * BLOCK_SIZE, BLOCK_SIZE);
                (void)write_blocks(&block_buf, b, 1);

                allocated++;
                break;
            }
        }
    }

    // Kalau masih kurang → alokasi indirect block (i_block[12])
    if (allocated < blocks_needed)
    {
        // Cari 1 block kosong untuk indirect table
        uint32_t indirect_block = 0xFFFFFFFF;
        for (uint32_t b = 0; b < total_blocks; b++)
        {
            if (!(bitmap.buf[b / 8] & (1 << (b % 8))))
            {
                bitmap.buf[b / 8] |= (1 << (b % 8));
                indirect_block = b;
                node->i_block[12] = b;
                break;
            }
        }

        if (indirect_block != 0xFFFFFFFF)
        {
            struct BlockBuffer indirect_buf;
            memset(&indirect_buf, 0, sizeof(indirect_buf));
            uint32_t *indirect_ptr = (uint32_t *)indirect_buf.buf;

            for (uint32_t j = 0; j < BLOCK_SIZE / 4 && allocated < blocks_needed; j++)
            {
                for (uint32_t b = 0; b < total_blocks; b++)
                {
                    if (!(bitmap.buf[b / 8] & (1 << (b % 8))))
                    {
                        bitmap.buf[b / 8] |= (1 << (b % 8));
                        indirect_ptr[j] = b;

                        struct BlockBuffer block_buf;
                        memset(&block_buf, 0, sizeof(block_buf));
                        memcpy(block_buf.buf, data + allocated * BLOCK_SIZE, BLOCK_SIZE);
                        (void)write_blocks(&block_buf, b, 1);

                        allocated++;
                        break;
                    }
                }
            }

            // Tulis block indirect-nya
            (void)write_blocks(&indirect_buf, indirect_block, 1);
        }
    }

    // Update bitmap, superblock, bgd
    (void)write_blocks(&bitmap, bgd->bg_block_bitmap, 1);

    if (allocated != blocks_needed) {          /* out-of-space safety */
        printf("EXT2: out of space - only %u/%u blocks allocated\n",
            allocated, blocks_needed);
        /* rollback bitmap & counters */
        for (uint32_t i = 0; i < 12; i++) if (node->i_block[i])  { MARK_BLOCK_FREE(&bitmap,node->i_block[i]); }
        if (node->i_block[12])     { MARK_BLOCK_FREE(&bitmap,node->i_block[12]); }
        (void)write_blocks(&bitmap, bgd->bg_block_bitmap, 1);
        return;
    }
    superblock.s_free_blocks_count -= allocated;
    bgd->bg_free_blocks_count -= allocated;

    (void)write_blocks(&superblock, 1, 1);
    (void)write_blocks(&bgdt, 2, 1);
}

// Inisialisasi tabel direktori (entry . dan ..)
// Inisialisasi tabel direktori (entry . dan ..) - DIPERBAIKI
void init_directory_table(struct EXT2Inode *node, uint32_t inode, uint32_t parent_inode)
{
    struct BlockBuffer buffer;
    memset(&buffer, 0, sizeof(struct BlockBuffer));

    // Entry "." (current directory)
    struct EXT2DirectoryEntry *current_entry = (struct EXT2DirectoryEntry *)buffer.buf;
    current_entry->inode = inode;
    current_entry->name_len = 1;
    current_entry->file_type = EXT2_FT_DIR;
    current_entry->rec_len = get_entry_record_len(1); // Hanya ukuran yang dibutuhkan
    char *current_name = get_entry_name(current_entry);
    current_name[0] = '.';

    // Entry ".." (parent directory)
    struct EXT2DirectoryEntry *parent_entry = get_next_directory_entry(current_entry);
    parent_entry->inode = parent_inode;
    parent_entry->name_len = 2;
    parent_entry->file_type = EXT2_FT_DIR;
    parent_entry->rec_len = get_entry_record_len(2);

    char *parent_name = get_entry_name(parent_entry);
    parent_name[0] = '.';
    parent_name[1] = '.';

    printf("DEBUG init_directory: dot_rec_len=%u, dotdot_rec_len=%u, remaining=%u\n",
           current_entry->rec_len, parent_entry->rec_len,
           BLOCK_SIZE - current_entry->rec_len - parent_entry->rec_len);

    node->i_mode = EXT2_S_IFDIR;
    node->i_size = BLOCK_SIZE;
    node->i_blocks = 1 * SECTORS_PER_BLOCK;

    allocate_node_blocks(&buffer, node, inode_to_bgd(inode));

    struct EXT2DirectoryEntry *empty = get_next_directory_entry(parent_entry);
    empty->inode = 0;
    empty->rec_len = BLOCK_SIZE
                      - current_entry->rec_len
                      - parent_entry->rec_len;
    empty->name_len = 0;
    empty->file_type = 0;
}

// Mengecek apakah storage kosong
bool is_empty_storage(void)
{
    struct BlockBuffer boot_block;
    (void)read_blocks(&boot_block, BOOT_SECTOR, 1);
    return memcmp(boot_block.buf, fs_signature, BLOCK_SIZE) != 0;
}

// Mengecek apakah direktori kosong
bool is_directory_empty(uint32_t inode)
{
    struct EXT2Inode node;
    struct BlockBuffer buffer;
    uint32_t bgd_index = inode_to_bgd(inode);
    uint32_t local_index = inode_to_local(inode);
    struct EXT2BlockGroupDescriptorTable bgdt;
    (void)read_blocks(&bgdt, 2, 1);
    uint32_t inode_table_block = bgdt.table[bgd_index].bg_inode_table;
    uint32_t table_idx = local_index / INODES_PER_TABLE;
    (void)read_blocks(&buffer, inode_table_block + table_idx, 1);
    struct EXT2Inode *inodes = (struct EXT2Inode *)buffer.buf;
    node = inodes[local_index % INODES_PER_TABLE];
    (void)read_blocks(&buffer, node.i_block[0], 1);
    uint32_t offset = get_dir_first_child_offset(&buffer);
    struct EXT2DirectoryEntry *entry = get_directory_entry(&buffer, offset);
    return entry->inode == 0;
}

// Alokasi inode baru
// Alokasi inode baru - WITH DEBUG
// Alokasi inode baru - FIXED VERSION
// Alokasi inode baru - SUPER SIMPLE VERSION
uint32_t allocate_node(void)
{
    printf("DEBUG allocate_node: Starting SIMPLE inode allocation\n");

    struct BlockBuffer inode_bitmap;
    printf("DEBUG: Reading superblock and BGDT\n");
    (void)read_blocks(&superblock, 1, 1);
    (void)read_blocks(&bgdt, 2, 1);

    printf("DEBUG: superblock.s_free_inodes_count = %u\n", superblock.s_free_inodes_count);

    // Gunakan BGD 0 langsung
    printf("DEBUG: Using BGD 0, free_inodes = %u\n", bgdt.table[0].bg_free_inodes_count);

    if (bgdt.table[0].bg_free_inodes_count == 0)
    {
        printf("DEBUG: No free inodes in BGD 0!\n");
        return 0;
    }

    printf("DEBUG: Reading inode bitmap from block %u\n", bgdt.table[0].bg_inode_bitmap);
    (void)read_blocks(&inode_bitmap, bgdt.table[0].bg_inode_bitmap, 1);

    // SUPER SIMPLE: Coba inode 2, 3, 4, 5... secara berurutan
    for (uint32_t inode_bit = 1; inode_bit < 32; inode_bit++) // Skip inode 0, mulai dari 1
    {
        uint32_t byte_idx = inode_bit / 8;
        uint32_t bit_idx = inode_bit % 8;

        printf("DEBUG: Checking inode_bit=%u, byte=%u, bit=%u\n", inode_bit, byte_idx, bit_idx);

        if ((inode_bitmap.buf[byte_idx] & (1 << bit_idx)) == 0)
        {
            printf("DEBUG: Found free inode at bit %u\n", inode_bit);

            // Mark inode as used
            inode_bitmap.buf[byte_idx] |= (1 << bit_idx);

            printf("DEBUG: Writing updated inode bitmap\n");
            (void)write_blocks(&inode_bitmap, bgdt.table[0].bg_inode_bitmap, 1);

            // Update counters
            bgdt.table[0].bg_free_inodes_count--;
            superblock.s_free_inodes_count--;

            printf("DEBUG: Updating BGDT and superblock\n");
            (void)write_blocks(&bgdt, 2, 1);
            (void)write_blocks(&superblock, 1, 1);

            uint32_t new_inode = inode_bit + 1; // Inode numbers start from 1
            printf("DEBUG: Allocated inode %u successfully\n", new_inode);
            return new_inode;
        }
        else
        {
            printf("DEBUG: Inode bit %u is already used\n", inode_bit);
        }
    }

    printf("DEBUG: No free inodes found in first 32 slots\n");
    return 0;
}

// Sinkronisasi inode ke disk
void sync_node(struct EXT2Inode *node, uint32_t inode)
{
    struct BlockBuffer buffer;
    uint32_t bgd_index = inode_to_bgd(inode);
    uint32_t local_index = inode_to_local(inode);
    struct EXT2BlockGroupDescriptorTable bgdt;
    (void)read_blocks(&bgdt, 2, 1);
    uint32_t inode_table_block = bgdt.table[bgd_index].bg_inode_table;
    uint32_t table_idx = local_index / INODES_PER_TABLE;
    (void)read_blocks(&buffer, inode_table_block + table_idx, 1);
    struct EXT2Inode *inodes = (struct EXT2Inode *)buffer.buf;
    inodes[local_index % INODES_PER_TABLE] = *node;
    (void)write_blocks(&buffer, inode_table_block + table_idx, 1);
}

// Membaca direktori, mencari entry direktori sesuai request
int8_t read_directory(struct EXT2DriverRequest *request)
{
    struct EXT2Inode parent_node;
    struct BlockBuffer buffer;
    uint32_t parent_bgd_index = inode_to_bgd(request->parent_inode);
    uint32_t parent_local_index = inode_to_local(request->parent_inode);
    struct EXT2BlockGroupDescriptorTable bgdt;
    (void)read_blocks(&bgdt, 2, 1);
    uint32_t parent_inode_table_block = bgdt.table[parent_bgd_index].bg_inode_table;
    uint32_t parent_table_idx = parent_local_index / INODES_PER_TABLE;
    (void)read_blocks(&buffer, parent_inode_table_block + parent_table_idx, 1);
    struct EXT2Inode *inodes = (struct EXT2Inode *)buffer.buf;
    parent_node = inodes[parent_local_index % INODES_PER_TABLE];
    if ((parent_node.i_mode & EXT2_S_IFDIR) == 0)
        return 3;
    (void)read_blocks(&buffer, parent_node.i_block[0], 1);
    uint32_t offset = 0;
    struct EXT2DirectoryEntry *entry = get_directory_entry(&buffer, offset);
    while (offset < BLOCK_SIZE)
    {
        if (entry->inode == 0)
            break;
        char *entry_name = get_entry_name(entry);
        if (entry->name_len == request->name_len &&
            memcmp(entry_name, request->name, request->name_len) == 0 &&
            entry->file_type == EXT2_FT_DIR)
        {
            *((uint32_t *)request->buf) = entry->inode;
            return 0;
        }
        offset += entry->rec_len;
        entry = get_directory_entry(&buffer, offset);
    }
    return 2;
}

// Membaca file sesuai request
int8_t read(struct EXT2DriverRequest request)
{
    struct EXT2Inode parent_node;
    struct BlockBuffer buffer;
    uint32_t parent_bgd_index = inode_to_bgd(request.parent_inode);
    uint32_t parent_local_index = inode_to_local(request.parent_inode);
    struct EXT2BlockGroupDescriptorTable bgdt;
    (void)read_blocks(&bgdt, 2, 1);
    uint32_t parent_inode_table_block = bgdt.table[parent_bgd_index].bg_inode_table;
    uint32_t parent_table_idx = parent_local_index / INODES_PER_TABLE;
    (void)read_blocks(&buffer, parent_inode_table_block + parent_table_idx, 1);
    struct EXT2Inode *inodes = (struct EXT2Inode *)buffer.buf;
    parent_node = inodes[parent_local_index % INODES_PER_TABLE];
    if ((parent_node.i_mode & EXT2_S_IFDIR) == 0)
        return 4;
    (void)read_blocks(&buffer, parent_node.i_block[0], 1);
    uint32_t offset = 0;
    struct EXT2DirectoryEntry *entry = get_directory_entry(&buffer, offset);
    uint32_t target_inode = 0;
    while (offset < BLOCK_SIZE)
    {
        if (entry->inode == 0)
            break;
        char *entry_name = get_entry_name(entry);
        if (entry->name_len == request.name_len &&
            memcmp(entry_name, request.name, request.name_len) == 0 &&
            entry->file_type == EXT2_FT_REG_FILE)
        {
            target_inode = entry->inode;
            break;
        }
        offset += entry->rec_len;
        entry = get_directory_entry(&buffer, offset);
    }
    if (target_inode == 0)
        return 3;
    uint32_t file_bgd_index = inode_to_bgd(target_inode);
    uint32_t file_local_index = inode_to_local(target_inode);
    uint32_t file_inode_table_block = bgdt.table[file_bgd_index].bg_inode_table;
    uint32_t file_table_idx = file_local_index / INODES_PER_TABLE;
    (void)read_blocks(&buffer, file_inode_table_block + file_table_idx, 1);
    inodes = (struct EXT2Inode *)buffer.buf;
    struct EXT2Inode file_node = inodes[file_local_index % INODES_PER_TABLE];
    if ((file_node.i_mode & EXT2_S_IFREG) == 0)
        return 1;
    if (request.buffer_size < file_node.i_size)
        return 2;
    uint32_t bytes_read = 0;
    uint32_t blocks_needed = (file_node.i_blocks + SECTORS_PER_BLOCK - 1) / SECTORS_PER_BLOCK;
    for (uint32_t i = 0; i < 12 && i < blocks_needed; i++)
    {
        (void)read_blocks(&buffer, file_node.i_block[i], 1);
        uint32_t bytes_to_copy = file_node.i_size - bytes_read;
        if (bytes_to_copy > BLOCK_SIZE)
            bytes_to_copy = BLOCK_SIZE;
        memcpy((uint8_t *)request.buf + bytes_read, buffer.buf, bytes_to_copy);
        bytes_read += bytes_to_copy;
        if (bytes_read >= file_node.i_size)
            break;
    }
    if (bytes_read < file_node.i_size && blocks_needed > 12)
    {
        struct BlockBuffer indirect_buffer;
        (void)read_blocks(&indirect_buffer, file_node.i_block[12], 1);
        uint32_t *indirect_blocks = (uint32_t *)indirect_buffer.buf;
        for (uint32_t i = 0; i < BLOCK_SIZE / sizeof(uint32_t) && bytes_read < file_node.i_size; i++)
        {
            (void)read_blocks(&buffer, indirect_blocks[i], 1);
            uint32_t bytes_to_copy = file_node.i_size - bytes_read;
            if (bytes_to_copy > BLOCK_SIZE)
                bytes_to_copy = BLOCK_SIZE;
            memcpy((uint8_t *)request.buf + bytes_read, buffer.buf, bytes_to_copy);
            bytes_read += bytes_to_copy;
        }
    }
    return 0;
}

/// Menulis file atau direktori baru ke dalam parent directory - WITH FULL DEBUG
// Menulis file atau direktori baru ke dalam parent directory - FULL DEBUG
int8_t write(struct EXT2DriverRequest *request)
{
    printf("=== WRITE DEBUG START ===\n");
    printf("parent_inode=%u, name=%s, name_len=%u, buffer_size=%u\n",
           request->parent_inode, request->name_len, request->name,
           request->name_len, request->buffer_size);

    // Validasi dasar
    if (request->parent_inode == 0)
    {
        printf("ERROR: parent_inode is 0\n");
        return 2;
    }
    if (request->name_len > 12)
    {
        printf("ERROR: name too long\n");
        return -1;
    }

    // Load BGDT
    printf("DEBUG: Loading BGDT...\n");
    (void)read_blocks(&bgdt, 2, 1);
    printf("BGDT loaded\n");

    // Dapatkan parent inode
    uint32_t parent_bgd = inode_to_bgd(request->parent_inode);
    uint32_t parent_local = inode_to_local(request->parent_inode);
    uint32_t parent_table_block = bgdt.table[parent_bgd].bg_inode_table;
    uint32_t inode_block_idx = parent_local / INODES_PER_TABLE;

    printf("parent_bgd=%u, parent_local=%u, parent_table_block=%u\n",
           parent_bgd, parent_local, parent_table_block);

    printf("DEBUG: Loading parent inode...\n");
    struct BlockBuffer buffer;
    (void)read_blocks(&buffer, parent_table_block + inode_block_idx, 1);
    struct EXT2Inode *inodes = (struct EXT2Inode *)buffer.buf;
    struct EXT2Inode *parent_inode = &inodes[parent_local % INODES_PER_TABLE];

    printf("parent inode loaded, i_mode=0x%x, i_block[0]=%u\n",
           parent_inode->i_mode, parent_inode->i_block[0]);

    // Pastikan parent adalah direktori
    if ((parent_inode->i_mode & EXT2_S_IFDIR) == 0)
    {
        printf("ERROR: parent is not directory\n");
        return 2;
    }

    // Baca directory block
    printf("DEBUG: Loading directory block %u...\n", parent_inode->i_block[0]);
    (void)read_blocks(&buffer, parent_inode->i_block[0], 1);
    printf("Directory block loaded\n");

    // Debug: Print existing entries
    printf("=== EXISTING ENTRIES ===\n");
    uint32_t debug_offset = 0;
    while (debug_offset < BLOCK_SIZE)
    {
        struct EXT2DirectoryEntry *debug_entry = get_directory_entry(&buffer, debug_offset);
        if (debug_entry->inode == 0)
        {
            printf("Found empty entry at offset %u\n", debug_offset);
            break;
        }
        char *debug_name = get_entry_name(debug_entry);
        printf("offset=%u, inode=%u, rec_len=%u, name_len=%u, name=%s\n",
               debug_offset, debug_entry->inode, debug_entry->rec_len,
               debug_entry->name_len, debug_entry->name_len, debug_name);
        debug_offset += debug_entry->rec_len;
    }

    // Scan directory entries
    printf("DEBUG: Scanning directory entries...\n");
    uint32_t offset = 0;
    struct EXT2DirectoryEntry *entry;
    uint32_t last_entry_end = 0;

    while (offset < BLOCK_SIZE)
    {
        entry = get_directory_entry(&buffer, offset);

        // Jika entry kosong, kita sampai di akhir
        if (entry->inode == 0)
        {
            printf("Reached end of entries at offset %u\n", offset);
            break;
        }

        // Cek duplikat nama
        char *entry_name = get_entry_name(entry);
        if (entry->name_len == request->name_len &&
            memcmp(entry_name, request->name, request->name_len) == 0)
        {
            printf("ERROR: Duplicate name found\n");
            return 1; // File sudah ada
        }

        // Track posisi akhir entry terakhir
        last_entry_end = offset + entry->rec_len;
        offset += entry->rec_len;

        printf("Processed entry, last_entry_end now = %u\n", last_entry_end);

        // Safety check
        if (offset >= BLOCK_SIZE)
        {
            printf("Reached block size limit\n");
            break;
        }
    }

    // Hitung ukuran entry baru yang dibutuhkan
    uint16_t new_entry_size = get_entry_record_len(request->name_len);
    printf("new_entry_size=%u, last_entry_end=%u, space_needed=%u\n",
           new_entry_size, last_entry_end, last_entry_end + new_entry_size);

    // Cek apakah ada ruang di akhir block
    if (last_entry_end + new_entry_size > BLOCK_SIZE)
    {
        printf("ERROR: Not enough space in directory block\n");
        return -1; // Tidak cukup ruang
    }

    // Alokasi inode baru
    printf("DEBUG: About to allocate new inode...\n");
    uint32_t new_inode = allocate_node();
    if (new_inode == 0)
    {
        printf("ERROR: Failed to allocate inode\n");
        return -1;
    }
    printf("New inode allocated: %u\n", new_inode);

    // Buat entry baru di akhir
    printf("DEBUG: Creating new directory entry...\n");
    struct EXT2DirectoryEntry *new_entry = get_directory_entry(&buffer, last_entry_end);
    new_entry->inode = new_inode;
    new_entry->rec_len = BLOCK_SIZE - last_entry_end; // Sampai akhir block
    new_entry->name_len = request->name_len;
    new_entry->file_type = (request->buffer_size == 0) ? EXT2_FT_DIR : EXT2_FT_REG_FILE;

    // Copy nama file
    char *new_name = get_entry_name(new_entry);
    memcpy(new_name, request->name, request->name_len);

    printf("New entry created at offset %u: inode=%u, rec_len=%u, name=%s, type=%u\n",
           last_entry_end, new_entry->inode, new_entry->rec_len,
           new_entry->name_len, new_name, new_entry->file_type);

    // Tulis directory block kembali
    printf("DEBUG: Writing directory block back to disk...\n");
    (void)write_blocks(&buffer, parent_inode->i_block[0], 1);
    printf("Directory block written successfully\n");

    // Buat inode untuk file/direktori baru
    printf("DEBUG: Creating new inode structure...\n");
    struct EXT2Inode new_node;
    memset(&new_node, 0, sizeof(struct EXT2Inode));

    if (request->buffer_size == 0)
    {
        printf("DEBUG: Creating directory - calling init_directory_table...\n");
        // Direktori baru
        new_node.i_mode = EXT2_S_IFDIR;
        init_directory_table(&new_node, new_inode, request->parent_inode);
        printf("DEBUG: init_directory_table completed successfully\n");
        bgdt.table[parent_bgd].bg_used_dirs_count++;
        printf("DEBUG: Updated bg_used_dirs_count\n");
    }
    else
    {
        printf("DEBUG: Creating file - setting up inode...\n");
        // File biasa
        new_node.i_mode = EXT2_S_IFREG;
        new_node.i_size = request->buffer_size;
        uint32_t blocks = (request->buffer_size + BLOCK_SIZE - 1) / BLOCK_SIZE;
        new_node.i_blocks = blocks * SECTORS_PER_BLOCK;
        printf("DEBUG: File inode setup: size=%u, blocks=%u\n", new_node.i_size, new_node.i_blocks);

        printf("DEBUG: Calling allocate_node_blocks...\n");
        allocate_node_blocks(request->buf, &new_node, parent_bgd);
        printf("DEBUG: allocate_node_blocks completed successfully\n");
    }

    // Simpan inode baru
    printf("DEBUG: Syncing new inode to disk...\n");
    sync_node(&new_node, new_inode);
    printf("DEBUG: sync_node completed successfully\n");

    printf("DEBUG: Writing updated BGDT to disk...\n");
    (void)write_blocks(&bgdt, 2, 1);
    printf("DEBUG: BGDT written successfully\n");

    // Verifikasi: baca ulang directory
    printf("=== VERIFICATION - Reading directory again ===\n");
    (void)read_blocks(&buffer, parent_inode->i_block[0], 1);
    debug_offset = 0;
    while (debug_offset < BLOCK_SIZE)
    {
        struct EXT2DirectoryEntry *debug_entry = get_directory_entry(&buffer, debug_offset);
        if (debug_entry->inode == 0)
        {
            printf("VERIFY: Found empty entry at offset %u\n", debug_offset);
            break;
        }
        char *debug_name = get_entry_name(debug_entry);
        printf("VERIFY: offset=%u, inode=%u, rec_len=%u, name=%s, type=%u\n",
               debug_offset, debug_entry->inode, debug_entry->rec_len,
               debug_entry->name_len, debug_name, debug_entry->file_type);
        debug_offset += debug_entry->rec_len;
    }

    printf("=== WRITE DEBUG END - SUCCESS ===\n");
    return 0;
}

/**
 * @brief create a new EXT2 filesystem. Will write fs_signature into boot sector,
 * initialize super block, bgd table, block and inode bitmap, and create root directory
 */
void create_ext2(void)
{
    // 1. Tulis fs_signature ke boot sector
    (void)write_blocks((void *)fs_signature, BOOT_SECTOR, 1);

    // 2. Inisialisasi superblock (blok 1)
    memset(&superblock, 0, sizeof(superblock));
    superblock.s_inodes_count = INODES_PER_GROUP * GROUPS_COUNT;
    superblock.s_blocks_count = DISK_SPACE / BLOCK_SIZE;
    superblock.s_r_blocks_count = 0;
    superblock.s_free_inodes_count = superblock.s_inodes_count - 1;                            // root inode terpakai
    superblock.s_free_blocks_count = superblock.s_blocks_count - 3 - INODES_TABLE_BLOCK_COUNT; // boot, sb, bgdt, table
    superblock.s_first_data_block = 1;
    superblock.s_first_ino = 1;
    superblock.s_blocks_per_group = BLOCKS_PER_GROUP;
    superblock.s_frags_per_group = BLOCKS_PER_GROUP;
    superblock.s_inodes_per_group = INODES_PER_GROUP;
    superblock.s_magic = EXT2_SUPER_MAGIC;
    superblock.s_prealloc_blocks = 0;
    superblock.s_prealloc_dir_blocks = 0;

    (void)write_blocks(&superblock, 1, 1);

    // 3. Inisialisasi block group descriptor (blok 2)
    memset(&bgdt, 0, sizeof(bgdt));
    uint32_t block_bitmap_block = 3;
    uint32_t inode_bitmap_block = 4;
    uint32_t inode_table_block = 5;
    uint32_t first_data_block = inode_table_block + INODES_TABLE_BLOCK_COUNT;

    bgdt.table[0].bg_block_bitmap = block_bitmap_block;
    bgdt.table[0].bg_inode_bitmap = inode_bitmap_block;
    bgdt.table[0].bg_inode_table = inode_table_block;
    bgdt.table[0].bg_free_blocks_count = superblock.s_free_blocks_count;
    bgdt.table[0].bg_free_inodes_count = superblock.s_free_inodes_count;
    bgdt.table[0].bg_used_dirs_count = 1;

    (void)write_blocks(&bgdt, 2, 1);

    // 4. Tandai block bitmap
    struct BlockBuffer bitmap;
    memset(&bitmap, 0, sizeof(bitmap));
    for (uint32_t i = 0; i < first_data_block; i++)
    {
        bitmap.buf[i / 8] |= (1 << (i % 8));
    }
    (void)write_blocks(&bitmap, block_bitmap_block, 1);

    // 5. Tandai inode bitmap (inode 1 = root)
    memset(&bitmap, 0, sizeof(bitmap));
    bitmap.buf[0] |= 1 << 0;
    (void)write_blocks(&bitmap, inode_bitmap_block, 1);

    // 6. Inisialisasi root inode
    struct BlockBuffer inode_table_buf;
    memset(&inode_table_buf, 0, sizeof(inode_table_buf));
    struct EXT2Inode *inode_table = (struct EXT2Inode *)inode_table_buf.buf;

    init_directory_table(&inode_table[0], 1, 1); // inode 1, parent 1 (root)
    (void)write_blocks(&inode_table_buf, inode_table_block, 1);
}

/**
 * @brief Initialize file system driver state, if is_empty_storage() then create_ext2()
 * Else, read and cache super block (located at block 1) and bgd table (located at block 2) into state
 */
void initialize_filesystem_ext2(void)
{
    if (is_empty_storage())
    {
        create_ext2();
    }
    else
    {
        // Load superblock dari block 1 ke RAM
        (void)read_blocks(&superblock, 1, 1);
        // Load block group descriptor dari block 2 ke RAM
        (void)read_blocks(&bgdt, 2, 1);
    }
}

int8_t delete(struct EXT2DriverRequest request)
{
    struct EXT2Inode parent_node;
    struct BlockBuffer buffer;
    uint32_t parent_bgd_index = inode_to_bgd(request.parent_inode);
    uint32_t parent_local_index = inode_to_local(request.parent_inode);

    (void)read_blocks(&bgdt, 2, 1);
    uint32_t parent_inode_table_block = bgdt.table[parent_bgd_index].bg_inode_table;
    uint32_t parent_table_idx = parent_local_index / INODES_PER_TABLE;
    (void)read_blocks(&buffer, parent_inode_table_block + parent_table_idx, 1);
    struct EXT2Inode *inodes = (struct EXT2Inode *)buffer.buf;
    parent_node = inodes[parent_local_index % INODES_PER_TABLE];

    if ((parent_node.i_mode & EXT2_S_IFDIR) == 0)
        return 3;

    (void)read_blocks(&buffer, parent_node.i_block[0], 1);
    uint32_t offset = 0;
    struct EXT2DirectoryEntry *entry = get_directory_entry(&buffer, offset);
    struct EXT2DirectoryEntry *target_entry = NULL;
    uint32_t prev_rec_len = 0;

    while (offset < BLOCK_SIZE)
    {
        if (entry->inode == 0)
        {
            // Merge dengan entry kosong sebelumnya jika ada
            if (offset > 0)
            {
                struct EXT2DirectoryEntry *prev = get_directory_entry(&buffer, offset - prev_rec_len);
                if (prev->inode == 0)
                {
                    prev->rec_len += entry->rec_len;
                    // skip entry ini
                    offset += entry->rec_len;
                    entry = get_directory_entry(&buffer, offset);
                    continue;
                }
            }
            break;
        }

        char *entry_name = get_entry_name(entry);
        if (entry->name_len == request.name_len &&
            memcmp(entry_name, request.name, request.name_len) == 0)
        {
            target_entry = entry;
            break;
        }

        prev_rec_len = entry->rec_len;
        offset += entry->rec_len;
        entry = get_directory_entry(&buffer, offset);
    }

    if (target_entry == NULL)
        return 1;

    if (request.is_directory && !is_directory_empty(target_entry->inode))
        return 2;

    deallocate_node(target_entry->inode);
    target_entry->inode = 0; // tandai entry tidak digunakan
    (void)write_blocks(&buffer, parent_node.i_block[0], 1);

    return 0;
}

void deallocate_node(uint32_t inode)
{
    struct EXT2Inode node;
    struct BlockBuffer buffer;

    uint32_t bgd_index = inode_to_bgd(inode);
    uint32_t local_index = inode_to_local(inode);

    // Baca inode table block
    (void)read_blocks(&bgdt, 2, 1);
    uint32_t inode_table_block = bgdt.table[bgd_index].bg_inode_table;
    uint32_t table_idx = local_index / INODES_PER_TABLE;
    (void)read_blocks(&buffer, inode_table_block + table_idx, 1);
    struct EXT2Inode *inodes = (struct EXT2Inode *)buffer.buf;

    node = inodes[local_index % INODES_PER_TABLE];

    // Dealokasi data blocks
    deallocate_blocks(node.i_block, node.i_blocks);

    // Bersihkan inode entry
    memset(&inodes[local_index % INODES_PER_TABLE], 0, sizeof(struct EXT2Inode));
    (void)write_blocks(&buffer, inode_table_block + table_idx, 1);

    // Bersihkan inode bitmap
    struct BlockBuffer inode_bitmap;
    (void)read_blocks(&inode_bitmap, bgdt.table[bgd_index].bg_inode_bitmap, 1);
    uint32_t byte_idx = local_index / 8;
    uint32_t bit_idx = local_index % 8;
    inode_bitmap.buf[byte_idx] &= ~(1 << bit_idx);
    (void)write_blocks(&inode_bitmap, bgdt.table[bgd_index].bg_inode_bitmap, 1);

    // Update superblock & bgdt
    superblock.s_free_inodes_count++;
    bgdt.table[bgd_index].bg_free_inodes_count++;

    (void)write_blocks(&superblock, 1, 1);
    (void)write_blocks(&bgdt, 2, 1);
}

void deallocate_blocks(void *loc, uint32_t blocks)
{
    uint32_t *block_list = (uint32_t *)loc;
    struct BlockBuffer block_bitmap;
    (void)read_blocks(&block_bitmap, bgdt.table[0].bg_block_bitmap, 1);

    // Bebaskan direct blocks (0–11)
    for (uint32_t i = 0; i < blocks && i < 12; i++)
    {
        if (block_list[i] == 0)
            continue;
        uint32_t block = block_list[i];
        // block_bitmap.buf[block / 8] &= ~(1 << (block % 8));
        MARK_BLOCK_FREE(&block_bitmap, block);
        block_list[i] = 0;
        superblock.s_free_blocks_count++;
        bgdt.table[0].bg_free_blocks_count++;
    }

    // Bebaskan indirect blocks (index ke-12)
    if (blocks > 12 && block_list[12] != 0)
    {
        struct BlockBuffer indirect_buf;
        (void)read_blocks(&indirect_buf, block_list[12], 1);
        uint32_t *indirect_blocks = (uint32_t *)indirect_buf.buf;

        for (uint32_t i = 0; i < BLOCK_SIZE / sizeof(uint32_t); i++)
        {
            if (indirect_blocks[i] == 0)
                continue;
            uint32_t block = indirect_blocks[i];
            block_bitmap.buf[block / 8] &= ~(1 << (block % 8));
            superblock.s_free_blocks_count++;
            bgdt.table[0].bg_free_blocks_count++;
        }

        // Bebaskan block indirect-nya sendiri
        block_bitmap.buf[block_list[12] / 8] &= ~(1 << (block_list[12] % 8));
        block_list[12] = 0;
        superblock.s_free_blocks_count++;
        bgdt.table[0].bg_free_blocks_count++;
    }

    // Commit block bitmap + superblock + bgdt
    (void)write_blocks(&block_bitmap, bgdt.table[0].bg_block_bitmap, 1);
    (void)write_blocks(&superblock, 1, 1);
    (void)write_blocks(&bgdt, 2, 1);
}