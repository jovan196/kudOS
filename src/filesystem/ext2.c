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
    'C', 'o', 'u', 'r', 's', 'e', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ',
    'D', 'e', 's', 'i', 'g', 'n', 'e', 'd', ' ', 'b', 'y', ' ', ' ', ' ', ' ', ' ',
    'L', 'a', 'b', ' ', 'S', 'i', 's', 't', 'e', 'r', ' ', 'I', 'T', 'B', ' ', ' ',
    'M', 'a', 'd', 'e', ' ', 'w', 'i', 't', 'h', ' ', '<', '3', ' ', ' ', ' ', ' ',
    '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '2', '0', '2', '5', '\n',
    [BLOCK_SIZE - 2] = 'O',
    [BLOCK_SIZE - 1] = 'k',
};

// Helper functions
char *get_entry_name(void *entry) {
    return (char *)((uint8_t *)entry + sizeof(struct EXT2DirectoryEntry));
}

struct EXT2DirectoryEntry *get_directory_entry(void *ptr, uint32_t offset) {
    return (struct EXT2DirectoryEntry *)((uint8_t *)ptr + offset);
}

struct EXT2DirectoryEntry *get_next_directory_entry(struct EXT2DirectoryEntry *entry) {
    return (struct EXT2DirectoryEntry *)((uint8_t *)entry + entry->rec_len);
}

uint16_t get_entry_record_len(uint8_t name_len) {
    uint16_t len = sizeof(struct EXT2DirectoryEntry) + name_len;
    return (len + 3) & ~3;
}

uint32_t get_dir_first_child_offset(void *ptr) {
    struct EXT2DirectoryEntry *dot_entry = get_directory_entry(ptr, 0);
    struct EXT2DirectoryEntry *dotdot_entry = get_next_directory_entry(dot_entry);
    return (uint8_t *)get_next_directory_entry(dotdot_entry) - (uint8_t *)ptr;
}

uint32_t inode_to_bgd(uint32_t inode) {
    return (inode - 1) / INODES_PER_GROUP;
}

uint32_t inode_to_local(uint32_t inode) {
    return (inode - 1) % INODES_PER_GROUP;
}

// Check if storage is empty - FUNGSI YANG HILANG!
bool is_empty_storage(void) {
    struct BlockBuffer boot_block;
    (void)read_blocks(&boot_block, BOOT_SECTOR, 1);
    return memcmp(boot_block.buf, fs_signature, BLOCK_SIZE) != 0;
}

void allocate_node_blocks(const uint8_t *ptr, struct EXT2Inode *node, uint32_t preferred_bgd) {
    kprintf("=== ALLOCATE_NODE_BLOCKS DEBUG ===\n");
    
    if (ptr == NULL) {
        kprintf("ALLOCATE ERROR: Input pointer is NULL!\n");
        return;
    }
    
    struct EXT2BlockGroupDescriptor *bgd = &bgdt.table[preferred_bgd];
    struct BlockBuffer bitmap;
    (void)read_blocks(&bitmap, bgd->bg_block_bitmap, 1);

    uint32_t blocks_needed = (node->i_blocks + SECTORS_PER_BLOCK - 1) / SECTORS_PER_BLOCK;
    uint32_t allocated = 0;
    uint32_t total_blocks = DISK_SPACE / BLOCK_SIZE;
    uint32_t file_size = node->i_size;
    
    kprintf("File size = %u, blocks needed = %u\n", file_size, blocks_needed);
    
    // PERBAIKAN: Gunakan volatile pointer untuk memastikan data dibaca dengan benar
    volatile const uint8_t *data = (volatile const uint8_t *)ptr;
    
    // Debug: Cek data dengan cara yang lebih aman
    kprintf("Data check:\n");
    kprintf("  First 4 bytes (hex): ");
    for(uint32_t i = 0; i < 4 && i < file_size; i++) {
        uint8_t byte = data[i];
        kprintf("0x%x ", byte);
    }
    kprintf("\n");
    
    kprintf("  First 4 bytes (char): ");
    for(uint32_t i = 0; i < 4 && i < file_size; i++) {
        uint8_t byte = data[i];
        if(byte >= 32 && byte <= 126) {
            kprintf("%c", byte);
        } else {
            kprintf(".");
        }
    }
    kprintf("\n");
    
    // Alokasi dan tulis blok
    for (uint32_t i = 0; i < 12 && allocated < blocks_needed; i++) {
        for (uint32_t b = 0; b < total_blocks; b++) {
            if (IS_BLOCK_FREE(&bitmap, b)) {
                MARK_BLOCK_USED(&bitmap, b);
                node->i_block[i] = b;

                struct BlockBuffer block_buf;
                memset(&block_buf, 0, sizeof(block_buf));
                
                uint32_t offset = allocated * BLOCK_SIZE;
                uint32_t bytes_to_write = (file_size - offset);
                if (bytes_to_write > BLOCK_SIZE) bytes_to_write = BLOCK_SIZE;
                
                kprintf("Writing block %u: offset=%u, size=%u\n", b, offset, bytes_to_write);
                
                // PERBAIKAN: Copy dengan memastikan source pointer valid
                for(uint32_t j = 0; j < bytes_to_write; j++) {
                    block_buf.buf[j] = data[offset + j];
                }
                
                // Verifikasi hasil copy
                kprintf("Block data (first 4 bytes): ");
                for(uint32_t j = 0; j < 4 && j < bytes_to_write; j++) {
                    kprintf("0x%x ", block_buf.buf[j]);
                }
                kprintf("\n");
                
                (void)write_blocks(&block_buf, b, 1);
                
                allocated++;
                break;
            }
        }
    }
    
    (void)write_blocks(&bitmap, bgd->bg_block_bitmap, 1);
    
    superblock.s_free_blocks_count -= allocated;
    bgd->bg_free_blocks_count -= allocated;

    (void)write_blocks(&superblock, 1, 1);
    (void)write_blocks(&bgdt, 2, 1);
    
    kprintf("=== ALLOCATE_NODE_BLOCKS DEBUG END ===\n");
}

// Initialize directory table - FIXED VERSION
void init_directory_table(struct EXT2Inode *node, uint32_t inode, uint32_t parent_inode) {
    kprintf("INIT_DIRECTORY_TABLE: Starting for inode %u\n", inode);
    
    struct BlockBuffer buffer;
    
    // PERBAIKAN CRITICAL: AGGRESSIVE CLEAR - Multiple methods untuk memastikan
    kprintf("INIT_DIRECTORY_TABLE: Clearing buffer aggressively...\n");
    
    // Method 1: memset dengan 0x00
    memset(&buffer, 0x00, sizeof(struct BlockBuffer));
    for(int i = 0; i < BLOCK_SIZE; i++) {
        buffer.buf[i] = 0x00;
    }
    
    // Method 3: Zero all bytes explicitly - FIX: gunakan uint32_t
    uint8_t *ptr = (uint8_t*)&buffer;
    for(uint32_t i = 0; i < sizeof(struct BlockBuffer); i++) {
        ptr[i] = 0x00;
    }
    
    kprintf("INIT_DIRECTORY_TABLE: Buffer cleared. First 8 bytes: ");
    for(uint32_t i = 0; i < 8; i++) {
        kprintf("%2x ", buffer.buf[i]);
    }
    kprintf("\n");

    // Entry "."
    struct EXT2DirectoryEntry *current_entry = (struct EXT2DirectoryEntry *)buffer.buf;
    current_entry->inode = inode;
    current_entry->name_len = 1;
    current_entry->file_type = EXT2_FT_DIR;
    current_entry->rec_len = get_entry_record_len(1);
    char *current_name = get_entry_name(current_entry);
    current_name[0] = '.';

    // Entry ".."
    struct EXT2DirectoryEntry *parent_entry = get_next_directory_entry(current_entry);
    parent_entry->inode = parent_inode;
    parent_entry->name_len = 2;
    parent_entry->file_type = EXT2_FT_DIR;
    parent_entry->rec_len = BLOCK_SIZE - current_entry->rec_len;

    char *parent_name = get_entry_name(parent_entry);
    parent_name[0] = '.';
    parent_name[1] = '.';

    kprintf("INIT_DIRECTORY_TABLE: Directory entries created. Buffer check: ");
    for(uint32_t i = 0; i < 16; i++) {
        kprintf("0x%x ", buffer.buf[i]);
    }
    kprintf("\n");

    node->i_mode = EXT2_S_IFDIR;
    node->i_size = BLOCK_SIZE;
    node->i_blocks = 1 * SECTORS_PER_BLOCK;

    kprintf("INIT_DIRECTORY_TABLE: About to call allocate_node_blocks\n");
    allocate_node_blocks(buffer.buf, node, inode_to_bgd(inode));
    kprintf("INIT_DIRECTORY_TABLE: Completed\n");
}

// Check if directory is empty
bool is_directory_empty(uint32_t inode) {
    struct EXT2Inode node;
    struct BlockBuffer buffer;
    uint32_t bgd_index = inode_to_bgd(inode);
    uint32_t local_index = inode_to_local(inode);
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

// Allocate new inode
uint32_t allocate_node(void) {
    kprintf("DEBUG allocate_node: Starting inode allocation\n");

    struct BlockBuffer inode_bitmap;
    (void)read_blocks(&superblock, 1, 1);
    (void)read_blocks(&bgdt, 2, 1);

    if (bgdt.table[0].bg_free_inodes_count == 0) {
        kprintf("DEBUG: No free inodes!\n");
        return 0;
    }

    (void)read_blocks(&inode_bitmap, bgdt.table[0].bg_inode_bitmap, 1);

    for (uint32_t inode_bit = 1; inode_bit < 32; inode_bit++) {
        uint32_t byte_idx = inode_bit / 8;
        uint32_t bit_idx = inode_bit % 8;

        if ((inode_bitmap.buf[byte_idx] & (1 << bit_idx)) == 0) {
        inode_bitmap.buf[byte_idx] |= (1 << bit_idx);
        // Tulis kembali inode bitmap
        (void)write_blocks(&inode_bitmap, bgdt.table[0].bg_inode_bitmap, 1);

        // Update counters
        bgdt.table[0].bg_free_inodes_count--;
        superblock.s_free_inodes_count--;
        (void)write_blocks(&bgdt, 2, 1);
        (void)write_blocks(&superblock, 1, 1);

            uint32_t new_inode = inode_bit + 1;
            kprintf("DEBUG: Allocated inode %u successfully\n", new_inode);
            return new_inode;
        }
    }

    kprintf("DEBUG: No free inodes found\n");
    return 0;
}

// Sync inode to disk
void sync_node(struct EXT2Inode *node, uint32_t inode) {
    struct BlockBuffer buffer;
    uint32_t bgd_index = inode_to_bgd(inode);
    uint32_t local_index = inode_to_local(inode);
    (void)read_blocks(&bgdt, 2, 1);
    uint32_t inode_table_block = bgdt.table[bgd_index].bg_inode_table;
    uint32_t table_idx = local_index / INODES_PER_TABLE;
    (void)read_blocks(&buffer, inode_table_block + table_idx, 1);
    struct EXT2Inode *inodes = (struct EXT2Inode *)buffer.buf;
    inodes[local_index % INODES_PER_TABLE] = *node;
    (void)write_blocks(&buffer, inode_table_block + table_idx, 1);
}

// Read directory to find entry
int8_t read_directory(struct EXT2DriverRequest *request) {
    struct EXT2Inode parent_node;
    struct BlockBuffer buffer;
    uint32_t parent_bgd_index = inode_to_bgd(request->parent_inode);
    uint32_t parent_local_index = inode_to_local(request->parent_inode);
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
    while (offset < BLOCK_SIZE) {
        struct EXT2DirectoryEntry *entry = get_directory_entry(&buffer, offset);
        if (entry->inode == 0)
            break;
        char *entry_name = get_entry_name(entry);
        if (entry->name_len == request->name_len &&
            memcmp(entry_name, request->name, request->name_len) == 0 &&
            entry->file_type == EXT2_FT_DIR) {
            if (request->buf)
                *((uint32_t *)request->buf) = entry->inode;
            return 0;
        }
        offset += entry->rec_len;
    }
    return 2;
}

// Read file
int8_t read(struct EXT2DriverRequest request) {
    kprintf("READ: Starting for file '%.*s'\n", request.name_len, request.name);

    // Load parent inode
    uint32_t parent_bgd_index = inode_to_bgd(request.parent_inode);
    uint32_t parent_local_index = inode_to_local(request.parent_inode);
    (void)read_blocks(&bgdt, 2, 1);
    uint32_t parent_inode_table_block = bgdt.table[parent_bgd_index].bg_inode_table;
    uint32_t parent_table_idx = parent_local_index / INODES_PER_TABLE;
    
    struct BlockBuffer buffer;
    (void)read_blocks(&buffer, parent_inode_table_block + parent_table_idx, 1);
    struct EXT2Inode *inodes = (struct EXT2Inode *)buffer.buf;
    struct EXT2Inode parent_node = inodes[parent_local_index % INODES_PER_TABLE];
    
    if ((parent_node.i_mode & EXT2_S_IFDIR) == 0) {
        kprintf("READ: Parent is not directory\n");
        return 4;
    }

    // Load directory block
    (void)read_blocks(&buffer, parent_node.i_block[0], 1);
    
    // Find file entry
    uint32_t offset = 0;
    uint32_t target_inode = 0;
    while (offset < BLOCK_SIZE) {
        struct EXT2DirectoryEntry *entry = get_directory_entry(&buffer, offset);
        if (entry->inode == 0) break;
        
        char *entry_name = get_entry_name(entry);
        if (entry->name_len == request.name_len &&
            memcmp(entry_name, request.name, request.name_len) == 0 &&
            entry->file_type == EXT2_FT_REG_FILE) {
            target_inode = entry->inode;
            break;
        }
        offset += entry->rec_len;
    }
    
    if (target_inode == 0) {
        kprintf("READ: File not found\n");
        return 3;
    }

    // Load file inode
    uint32_t file_bgd_index = inode_to_bgd(target_inode);
    uint32_t file_local_index = inode_to_local(target_inode);
    uint32_t file_inode_table_block = bgdt.table[file_bgd_index].bg_inode_table;
    uint32_t file_table_idx = file_local_index / INODES_PER_TABLE;
    (void)read_blocks(&buffer, file_inode_table_block + file_table_idx, 1);
    inodes = (struct EXT2Inode *)buffer.buf;
    struct EXT2Inode file_node = inodes[file_local_index % INODES_PER_TABLE];
    
    if ((file_node.i_mode & EXT2_S_IFREG) == 0) {
        kprintf("READ: Not a regular file\n");
        return 1;
    }
    
    if (request.buffer_size < file_node.i_size) {
        kprintf("READ: Buffer too small\n");
        return 2;
    }

    // Read file data
    uint32_t bytes_read = 0;
    uint32_t blocks_needed = (file_node.i_blocks + SECTORS_PER_BLOCK - 1) / SECTORS_PER_BLOCK;
    for (uint32_t i = 0; i < 12 && i < blocks_needed && bytes_read < file_node.i_size; i++) {
        if (file_node.i_block[i] == 0) continue;
        
        (void)read_blocks(&buffer, file_node.i_block[i], 1);
        uint32_t bytes_to_copy = file_node.i_size - bytes_read;
        if (bytes_to_copy > BLOCK_SIZE) bytes_to_copy = BLOCK_SIZE;
        memcpy((uint8_t *)request.buf + bytes_read, buffer.buf, bytes_to_copy);
        bytes_read += bytes_to_copy;
    }

    kprintf("READ: SUCCESS, read %u bytes\n", bytes_read);
    return 0;
}

// ===== DEBUGGING UNTUK MENCARI ROOT CAUSE =====

// 1. TAMBAHKAN DEBUG DI AWAL write() function di ext2.c:
int8_t write(struct EXT2DriverRequest *request) {
    kprintf("WRITE DEBUG: Function called with:\n");
    kprintf("  parent_inode = %u\n", request->parent_inode);
    kprintf("  name = '%.*s'\n", request->name_len, request->name);
    kprintf("  name_len = %u\n", request->name_len);
    kprintf("  buffer_size = %u\n", request->buffer_size);
    kprintf("  buf pointer = %p\n", request->buf);
    
    if (request->buf && request->buffer_size > 0) {
        kprintf("WRITE DEBUG: Buffer contents when entering write():\n");
        kprintf("  First 16 bytes: ");
        for(uint32_t i = 0; i < 16 && i < request->buffer_size; i++) {
            kprintf("0x%x ", ((uint8_t*)request->buf)[i]);
        }
        kprintf("\n");
        kprintf("  As characters: ");
        for(uint32_t i = 0; i < 16 && i < request->buffer_size; i++) {
            uint8_t byte = ((uint8_t*)request->buf)[i];
            if(byte >= 32 && byte <= 126) {
                kprintf("%c", byte);
            } else {
                kprintf(".");
            }
        }
        kprintf("\n");
    }
    
    kprintf("WRITE: Starting for ");
    for (uint8_t i = 0; i < request->name_len; i++) {
        kprintf("%c", request->name[i]);
    }
    kprintf(", size=%u\n", request->buffer_size);

    // Validasi parameter
    if (!request) return -1;
    if (request->parent_inode == 0) return -1;
    if (request->name_len == 0 || request->name_len > 12) return -1;
    if (!request->name) return -1;

    (void)read_blocks(&bgdt, 2, 1);

    // Load parent inode
    uint32_t parent_bgd = inode_to_bgd(request->parent_inode);
    uint32_t parent_local = inode_to_local(request->parent_inode);
    uint32_t parent_table_block = bgdt.table[parent_bgd].bg_inode_table;
    uint32_t inode_block_idx = parent_local / INODES_PER_TABLE;

    struct BlockBuffer buffer;
    (void)read_blocks(&buffer, parent_table_block + inode_block_idx, 1);
    struct EXT2Inode *inodes = (struct EXT2Inode *)buffer.buf;
    struct EXT2Inode parent_inode_data = inodes[parent_local % INODES_PER_TABLE];

    if ((parent_inode_data.i_mode & EXT2_S_IFDIR) == 0) return 2;

    // Load directory block
    struct BlockBuffer dir_buf;
    (void)read_blocks(&dir_buf, parent_inode_data.i_block[0], 1);

    // Cari entry terakhir yang valid & cek duplikasi
    uint32_t offset = 0;
    struct EXT2DirectoryEntry *last_entry = NULL;
    while (offset < BLOCK_SIZE) {
        struct EXT2DirectoryEntry *entry = get_directory_entry(&dir_buf, offset);
        if (entry->inode == 0) break;
        // Cek duplikasi nama
        char *entry_name = get_entry_name(entry);
        if (entry->name_len == request->name_len &&
            memcmp(entry_name, request->name, request->name_len) == 0) {
            kprintf("WRITE: Duplicate file name\n");
            return 1;
        }
        last_entry = entry;
        offset += entry->rec_len;
    }

    // Alokasikan inode baru
    uint32_t new_inode = allocate_node();
    if (new_inode == 0) {
        kprintf("WRITE: Failed to allocate inode\n");
        return -1;
    }

    // Buat inode baru
    struct EXT2Inode new_node;
    memset(&new_node, 0, sizeof(struct EXT2Inode));
    if (request->buffer_size == 0) {
        new_node.i_mode = EXT2_S_IFDIR;
        init_directory_table(&new_node, new_inode, request->parent_inode);
        bgdt.table[parent_bgd].bg_used_dirs_count++;
        // Update BGDT & Superblock untuk direktori baru
        (void)write_blocks(&bgdt, 2, 1);
        (void)write_blocks(&superblock, 1, 1);
    } else {
        new_node.i_mode = EXT2_S_IFREG;
        new_node.i_size = request->buffer_size;
        uint32_t blocks = (request->buffer_size + BLOCK_SIZE - 1) / BLOCK_SIZE;
        new_node.i_blocks = blocks * SECTORS_PER_BLOCK;
        if (request->buf) {
            allocate_node_blocks(request->buf, &new_node, parent_bgd);
        }
    }
    sync_node(&new_node, new_inode);
    // Setelah inode tersimpan, update free inode counter
    // (allocate_node sudah mengurangi, tapi sync_node tidak menulis counters)
    (void)write_blocks(&superblock, 1, 1);
    (void)write_blocks(&bgdt, 2, 1);

    uint16_t new_entry_size = get_entry_record_len(request->name_len);

    if (last_entry) {
        // Ada entry sebelumnya, cek apakah bisa split rec_len
        uint16_t last_entry_minlen = get_entry_record_len(last_entry->name_len);
        uint16_t space_left = last_entry->rec_len - last_entry_minlen;

        if (space_left >= new_entry_size) {
            // Pecah entry terakhir
            last_entry->rec_len = last_entry_minlen;
            struct EXT2DirectoryEntry *new_entry = get_directory_entry(last_entry, last_entry_minlen);
            new_entry->inode = new_inode;
            new_entry->name_len = request->name_len;
            new_entry->file_type = (request->buffer_size == 0) ? EXT2_FT_DIR : EXT2_FT_REG_FILE;
            new_entry->rec_len = space_left;
            memcpy(get_entry_name(new_entry), request->name, request->name_len);
            
            // Tulis kembali direktori & BGDT
            (void)write_blocks(&dir_buf, parent_inode_data.i_block[0], 1);
            (void)write_blocks(&bgdt, 2, 1);

            kprintf("WRITE: SUCCESS\n");
            return 0;
        }
    }

    // Jika tidak ada entry sebelumnya (direktori kosong) atau tidak cukup ruang split, cek apakah masih muat di akhir blok
    if (offset + new_entry_size <= BLOCK_SIZE) {
        struct EXT2DirectoryEntry *new_entry = get_directory_entry(&dir_buf, offset);
        new_entry->inode = new_inode;
        new_entry->name_len = request->name_len;
        new_entry->file_type = (request->buffer_size == 0) ? EXT2_FT_DIR : EXT2_FT_REG_FILE;
        new_entry->rec_len = BLOCK_SIZE - offset;
        memcpy(get_entry_name(new_entry), request->name, request->name_len);

        // Tulis kembali direktori & BGDT
        (void)write_blocks(&dir_buf, parent_inode_data.i_block[0], 1);
        (void)write_blocks(&bgdt, 2, 1);

        kprintf("WRITE: SUCCESS (first entry or empty slot)\n");
        return 0;
    } else {
        kprintf("WRITE: No space in directory\n");
        return -1;
    }
}

// Deallocate blocks
void deallocate_blocks(void *loc, uint32_t blocks) {
    kprintf("DEBUG deallocate_blocks: Starting, blocks=%u\n", blocks);
    
    uint32_t *block_list = (uint32_t *)loc;
    struct BlockBuffer block_bitmap;
    
    (void)read_blocks(&superblock, 1, 1);
    (void)read_blocks(&bgdt, 2, 1);
    (void)read_blocks(&block_bitmap, bgdt.table[0].bg_block_bitmap, 1);

    uint32_t sectors_to_blocks = (blocks + SECTORS_PER_BLOCK - 1) / SECTORS_PER_BLOCK;
    uint32_t deallocated_count = 0;

    // Free direct blocks
    for (uint32_t i = 0; i < sectors_to_blocks && i < 12; i++) {
        if (block_list[i] == 0) continue;
        
        uint32_t block = block_list[i];
        MARK_BLOCK_FREE(&block_bitmap, block);
        block_list[i] = 0;
        deallocated_count++;
        superblock.s_free_blocks_count++;
        bgdt.table[0].bg_free_blocks_count++;
    }

    // Free indirect blocks if needed
    if (sectors_to_blocks > 12 && block_list[12] != 0) {
        struct BlockBuffer indirect_buf;
        (void)read_blocks(&indirect_buf, block_list[12], 1);
        uint32_t *indirect_blocks = (uint32_t *)indirect_buf.buf;

        uint32_t indirect_blocks_needed = sectors_to_blocks - 12;
        uint32_t max_indirect = BLOCK_SIZE / sizeof(uint32_t);
        if (indirect_blocks_needed > max_indirect) {
            indirect_blocks_needed = max_indirect;
        }

        for (uint32_t i = 0; i < indirect_blocks_needed; i++) {
            if (indirect_blocks[i] == 0) continue;
            
            uint32_t block = indirect_blocks[i];
            MARK_BLOCK_FREE(&block_bitmap, block);
            deallocated_count++;
            superblock.s_free_blocks_count++;
            bgdt.table[0].bg_free_blocks_count++;
        }

        // Free indirect block itself
        MARK_BLOCK_FREE(&block_bitmap, block_list[12]);
        block_list[12] = 0;
        deallocated_count++;
        superblock.s_free_blocks_count++;
        bgdt.table[0].bg_free_blocks_count++;
    }

    (void)write_blocks(&block_bitmap, bgdt.table[0].bg_block_bitmap, 1);
    (void)write_blocks(&superblock, 1, 1);
    (void)write_blocks(&bgdt, 2, 1);
    
    kprintf("DEBUG deallocate_blocks: Completed, freed %u blocks\n", deallocated_count);
}

// Deallocate inode
void deallocate_node(uint32_t inode) {
    kprintf("DEBUG deallocate_node: Starting for inode %u\n", inode);
    
    uint32_t bgd_index = inode_to_bgd(inode);
    uint32_t local_index = inode_to_local(inode);

    // Load inode
    (void)read_blocks(&bgdt, 2, 1);
    uint32_t inode_table_block = bgdt.table[bgd_index].bg_inode_table;
    uint32_t table_idx = local_index / INODES_PER_TABLE;
    
    struct BlockBuffer buffer;
    (void)read_blocks(&buffer, inode_table_block + table_idx, 1);
    struct EXT2Inode *inodes = (struct EXT2Inode *)buffer.buf;
    struct EXT2Inode node = inodes[local_index % INODES_PER_TABLE];

    // Deallocate data blocks
    deallocate_blocks(node.i_block, node.i_blocks);

    // Clear inode entry
    memset(&inodes[local_index % INODES_PER_TABLE], 0, sizeof(struct EXT2Inode));
    (void)write_blocks(&buffer, inode_table_block + table_idx, 1);

    // Clear inode bitmap
    struct BlockBuffer inode_bitmap;
    (void)read_blocks(&inode_bitmap, bgdt.table[bgd_index].bg_inode_bitmap, 1);
    uint32_t byte_idx = local_index / 8;
    uint32_t bit_idx = local_index % 8;
    inode_bitmap.buf[byte_idx] &= ~(1 << bit_idx);
    (void)write_blocks(&inode_bitmap, bgdt.table[bgd_index].bg_inode_bitmap, 1);

    // Update counters
    (void)read_blocks(&superblock, 1, 1);
    superblock.s_free_inodes_count++;
    bgdt.table[bgd_index].bg_free_inodes_count++;

    (void)write_blocks(&superblock, 1, 1);
    (void)write_blocks(&bgdt, 2, 1);
    
    kprintf("DEBUG deallocate_node: Completed\n");
}

// Delete file or directory
int8_t delete(struct EXT2DriverRequest request) {
    kprintf("DELETE: Starting for '%.*s'\n", request.name_len, request.name);

    if (request.parent_inode == 0 || request.name_len == 0) {
        kprintf("DELETE: Invalid parameters\n");
        return 3;
    }

    // Load parent inode
    uint32_t parent_bgd = inode_to_bgd(request.parent_inode);
    uint32_t parent_local = inode_to_local(request.parent_inode);
    (void)read_blocks(&bgdt, 2, 1);
    uint32_t parent_table_block = bgdt.table[parent_bgd].bg_inode_table;
    uint32_t inode_block_idx = parent_local / INODES_PER_TABLE;

    struct BlockBuffer buffer;
    (void)read_blocks(&buffer, parent_table_block + inode_block_idx, 1);
    struct EXT2Inode *inodes = (struct EXT2Inode *)buffer.buf;
    struct EXT2Inode parent_node = inodes[parent_local % INODES_PER_TABLE];

    if ((parent_node.i_mode & EXT2_S_IFDIR) == 0) {
        kprintf("DELETE: Parent is not directory\n");
        return 3;
    }

    // Load directory block
    struct BlockBuffer dir_buf;
    (void)read_blocks(&dir_buf, parent_node.i_block[0], 1);

    // Find target entry
    uint32_t offset = 0;
    struct EXT2DirectoryEntry *target_entry = NULL;
    struct EXT2DirectoryEntry *prev_entry = NULL;

    while (offset < BLOCK_SIZE) {
        struct EXT2DirectoryEntry *entry = get_directory_entry(&dir_buf, offset);
        if (entry->inode == 0) break;

        char *entry_name = get_entry_name(entry);
        if (entry->name_len == request.name_len &&
            memcmp(entry_name, request.name, request.name_len) == 0) {
            
            // Check type match
            bool is_target_dir = (entry->file_type == EXT2_FT_DIR);
            if (request.is_directory && !is_target_dir) {
                kprintf("DELETE: Target is not a directory\n");
                return 1;
            }
            if (!request.is_directory && is_target_dir) {
                kprintf("DELETE: Target is a directory, not a file\n");
                return 1;
            }

            target_entry = entry;
            break;
        }

        prev_entry = entry;
        offset += entry->rec_len;
    }

    if (!target_entry) {
        kprintf("DELETE: Target not found\n");
        return 2;
    }

    // Deallocate target inode
    deallocate_node(target_entry->inode);

    // Remove directory entry by merging with previous entry
    if (prev_entry) {
        prev_entry->rec_len += target_entry->rec_len;
    } else {
        // First entry, just mark as empty
        target_entry->inode = 0;
    }

    // Write directory block
    (void)write_blocks(&dir_buf, parent_node.i_block[0], 1);
    // Setelah dealloc, update superblock & BGDT
    (void)write_blocks(&superblock, 1, 1);
    (void)write_blocks(&bgdt, 2, 1);

    kprintf("DELETE: SUCCESS\n");
    return 0;
}

// Create filesystem
void create_ext2(void) {
    // Write filesystem signature
    (void)write_blocks((void *)fs_signature, BOOT_SECTOR, 1);

    // Initialize superblock
    memset(&superblock, 0, sizeof(superblock));
    superblock.s_inodes_count = INODES_PER_GROUP * GROUPS_COUNT;
    superblock.s_blocks_count = DISK_SPACE / BLOCK_SIZE;
    superblock.s_r_blocks_count = 0;
    superblock.s_free_inodes_count = superblock.s_inodes_count - 1;
    superblock.s_free_blocks_count = superblock.s_blocks_count - 3 - INODES_TABLE_BLOCK_COUNT;
    superblock.s_first_data_block = 1;
    superblock.s_first_ino          = 11;    // minimal standard ext2
    /* --- ext2 tambahan --- */
    superblock.s_log_block_size     = 0;     // block=1024
    superblock.s_log_frag_size      = 0;

    superblock.s_blocks_per_group   = BLOCKS_PER_GROUP;
    superblock.s_frags_per_group    = BLOCKS_PER_GROUP;
    superblock.s_inodes_per_group   = INODES_PER_GROUP;

    superblock.s_magic              = EXT2_SUPER_MAGIC;
    superblock.s_state              = 1;     // cleanly unmounted
    superblock.s_errors             = 1;     // read-only on error
    superblock.s_minor_rev_level    = 0;

    superblock.s_lastcheck          = 0;
    superblock.s_checkinterval      = 0;
    superblock.s_creator_os         = 0;     // Linux
    superblock.s_rev_level          = 1;     // dynamic

    superblock.s_def_resuid         = 0;
    superblock.s_def_resgid         = 0;

    superblock.s_first_ino          = 11;
    superblock.s_inode_size         = sizeof(struct EXT2Inode); // 128
    superblock.s_block_group_nr     = 0;
    // Zero out the rest of the superblock


    (void)write_blocks(&superblock, 1, 1);

    // Initialize block group descriptor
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

    // Initialize block bitmap
    struct BlockBuffer bitmap;
    memset(&bitmap, 0, sizeof(bitmap));
    for (uint32_t i = 0; i < first_data_block; i++) {
        bitmap.buf[i / 8] |= (1 << (i % 8));
    }
    (void)write_blocks(&bitmap, block_bitmap_block, 1);

    // Initialize inode bitmap (reserve inode 1 dan inode 2 sebagai root)
    memset(&bitmap, 0, sizeof(bitmap));
    bitmap.buf[0] |= (1 << 0)    // inode 1: reserved
                   | (1 << 1);   // inode 2: root directory
    (void)write_blocks(&bitmap, inode_bitmap_block, 1);

    // Initialize root inode (inode 2)
    struct BlockBuffer inode_table_buf;
    memset(&inode_table_buf, 0, sizeof(inode_table_buf));
    struct EXT2Inode *inode_table = (struct EXT2Inode *)inode_table_buf.buf;

    // posisi [1] di array = inode number 2
    init_directory_table(&inode_table[1], 2, 2);
    inode_table[1].i_mode = EXT2_S_IFDIR;
    
    (void)write_blocks(&inode_table_buf, inode_table_block, 1);
    (void)write_blocks(&superblock, 1, 1);  // SB di block index 1
}

// Initialize filesystem
void initialize_filesystem_ext2(void) {
    if (is_empty_storage()) {
        create_ext2();
    } else {
        (void)read_blocks(&superblock, 1, 1);
        (void)read_blocks(&bgdt, 2, 1);
    }
}