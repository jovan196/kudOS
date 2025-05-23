#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "header/stdlib/string.h"
#include "header/filesystem/ext2.h"

// Signature filesystem
const uint8_t fs_signature[BLOCK_SIZE] = {
    'C', 'o', 'u', 'r', 's', 'e', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ',  ' ',
    'D', 'e', 's', 'i', 'g', 'n', 'e', 'd', ' ', 'b', 'y', ' ', ' ', ' ', ' ',  ' ',
    'L', 'a', 'b', ' ', 'S', 'i', 's', 't', 'e', 'r', ' ', 'I', 'T', 'B', ' ',  ' ',
    'M', 'a', 'd', 'e', ' ', 'w', 'i', 't', 'h', ' ', '<', '3', ' ', ' ', ' ',  ' ',
    '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '-', '2', '0', '2', '5', '\n',
    [BLOCK_SIZE-2] = 'O',
    [BLOCK_SIZE-1] = 'k',
};

// Mendapatkan pointer ke nama entry direktori
char *get_entry_name(void *entry) {
    return (char *)((uint8_t *)entry + sizeof(struct EXT2DirectoryEntry));
}

// Mendapatkan entry direktori pada offset tertentu
struct EXT2DirectoryEntry *get_directory_entry(void *ptr, uint32_t offset) {
    return (struct EXT2DirectoryEntry *)((uint8_t *)ptr + offset);
}

// Mendapatkan entry direktori berikutnya
struct EXT2DirectoryEntry *get_next_directory_entry(struct EXT2DirectoryEntry *entry) {
    return (struct EXT2DirectoryEntry *)((uint8_t *)entry + entry->rec_len);
}

// Menghitung panjang record entry direktori 
uint16_t get_entry_record_len(uint8_t name_len) {
    uint16_t len = sizeof(struct EXT2DirectoryEntry) + name_len;
    return (len + 3) & ~3;
}

// Mendapatkan offset anak pertama direktori 
uint32_t get_dir_first_child_offset(void *ptr) {
    struct EXT2DirectoryEntry *dot_entry = get_directory_entry(ptr, 0);
    struct EXT2DirectoryEntry *dotdot_entry = get_next_directory_entry(dot_entry);
    return (uint8_t *)get_next_directory_entry(dotdot_entry) - (uint8_t *)ptr;
}

// Mendapatkan index block group dari inode
uint32_t inode_to_bgd(uint32_t inode) {
    return (inode - 1) / INODES_PER_GROUP;
}

// Mendapatkan index lokal inode dalam block group
uint32_t inode_to_local(uint32_t inode) {
    return (inode - 1) % INODES_PER_GROUP;
}

// Inisialisasi tabel direktori (entry . dan ..)
void init_directory_table(struct EXT2Inode *node, uint32_t inode, uint32_t parent_inode) {
    struct BlockBuffer buffer;
    memset(&buffer, 0, sizeof(struct BlockBuffer));

    struct EXT2DirectoryEntry *current_entry = (struct EXT2DirectoryEntry *)buffer.buf;
    current_entry->inode = inode;
    current_entry->name_len = 1;
    current_entry->file_type = EXT2_FT_DIR;
    current_entry->rec_len = get_entry_record_len(1);
    char *current_name = get_entry_name(current_entry);
    current_name[0] = '.';

    struct EXT2DirectoryEntry *parent_entry = get_next_directory_entry(current_entry);
    parent_entry->inode = parent_inode;
    parent_entry->name_len = 2;
    parent_entry->file_type = EXT2_FT_DIR;
    parent_entry->rec_len = BLOCK_SIZE - current_entry->rec_len;
    char *parent_name = get_entry_name(parent_entry);
    parent_name[0] = '.';
    parent_name[1] = '.';

    node->i_mode = EXT2_S_IFDIR;
    node->i_size = BLOCK_SIZE;
    node->i_blocks = 1;

    allocate_node_blocks(&buffer, node, inode_to_bgd(inode));
}

// Mengecek apakah storage kosong 
bool is_empty_storage(void) {
    struct BlockBuffer boot_block;
    read_blocks(&boot_block, BOOT_SECTOR, 1);
    return memcmp(boot_block.buf, fs_signature, BLOCK_SIZE) != 0;
}

// Mengecek apakah direktori kosong 
bool is_directory_empty(uint32_t inode) {
    struct EXT2Inode node;
    struct BlockBuffer buffer;
    uint32_t bgd_index = inode_to_bgd(inode);
    uint32_t local_index = inode_to_local(inode);
    struct EXT2BlockGroupDescriptorTable bgdt;
    read_blocks(&bgdt, 2, 1);
    uint32_t inode_table_block = bgdt.table[bgd_index].bg_inode_table;
    uint32_t table_idx = local_index / INODES_PER_TABLE;
    read_blocks(&buffer, inode_table_block + table_idx, 1);
    struct EXT2Inode *inodes = (struct EXT2Inode *)buffer.buf;
    node = inodes[local_index % INODES_PER_TABLE];
    read_blocks(&buffer, node.i_block[0], 1);
    uint32_t offset = get_dir_first_child_offset(&buffer);
    struct EXT2DirectoryEntry *entry = get_directory_entry(&buffer, offset);
    return entry->inode == 0;
}

// Alokasi inode baru
uint32_t allocate_node(void) {
    struct EXT2Superblock superblock;
    struct EXT2BlockGroupDescriptorTable bgdt;
    struct BlockBuffer inode_bitmap;
    read_blocks(&superblock, 1, 1);
    read_blocks(&bgdt, 2, 1);
    uint32_t bgd_index = 0;
    for (; bgd_index < GROUPS_COUNT; bgd_index++) {
        if (bgdt.table[bgd_index].bg_free_inodes_count > 0) break;
    }
    if (bgd_index >= GROUPS_COUNT) return 0;
    read_blocks(&inode_bitmap, bgdt.table[bgd_index].bg_inode_bitmap, 1);
    uint32_t inode_bit = 0;
    for (; inode_bit < INODES_PER_GROUP; inode_bit++) {
        uint32_t byte_idx = inode_bit / 8;
        uint32_t bit_idx = inode_bit % 8;
        if ((inode_bitmap.buf[byte_idx] & (1 << bit_idx)) == 0) {
            inode_bitmap.buf[byte_idx] |= (1 << bit_idx);
            write_blocks(&inode_bitmap, bgdt.table[bgd_index].bg_inode_bitmap, 1);
            bgdt.table[bgd_index].bg_free_inodes_count--;
            superblock.s_free_inodes_count--;
            write_blocks(&bgdt, 2, 1);
            write_blocks(&superblock, 1, 1);
            return bgd_index * INODES_PER_GROUP + inode_bit + 1;
        }
    }
    return 0;
}

// Sinkronisasi inode ke disk
void sync_node(struct EXT2Inode *node, uint32_t inode) {
    struct BlockBuffer buffer;
    uint32_t bgd_index = inode_to_bgd(inode);
    uint32_t local_index = inode_to_local(inode);
    struct EXT2BlockGroupDescriptorTable bgdt;
    read_blocks(&bgdt, 2, 1);
    uint32_t inode_table_block = bgdt.table[bgd_index].bg_inode_table;
    uint32_t table_idx = local_index / INODES_PER_TABLE;
    read_blocks(&buffer, inode_table_block + table_idx, 1);
    struct EXT2Inode *inodes = (struct EXT2Inode *)buffer.buf;
    inodes[local_index % INODES_PER_TABLE] = *node;
    write_blocks(&buffer, inode_table_block + table_idx, 1);
}

// Membaca direktori, mencari entry direktori sesuai request
int8_t read_directory(struct EXT2DriverRequest *request) {
    struct EXT2Inode parent_node;
    struct BlockBuffer buffer;
    uint32_t parent_bgd_index = inode_to_bgd(request->parent_inode);
    uint32_t parent_local_index = inode_to_local(request->parent_inode);
    struct EXT2BlockGroupDescriptorTable bgdt;
    read_blocks(&bgdt, 2, 1);
    uint32_t parent_inode_table_block = bgdt.table[parent_bgd_index].bg_inode_table;
    uint32_t parent_table_idx = parent_local_index / INODES_PER_TABLE;
    read_blocks(&buffer, parent_inode_table_block + parent_table_idx, 1);
    struct EXT2Inode *inodes = (struct EXT2Inode *)buffer.buf;
    parent_node = inodes[parent_local_index % INODES_PER_TABLE];
    if ((parent_node.i_mode & EXT2_S_IFDIR) == 0) return 3;
    read_blocks(&buffer, parent_node.i_block[0], 1);
    uint32_t offset = 0;
    struct EXT2DirectoryEntry *entry = get_directory_entry(&buffer, offset);
    while (offset < BLOCK_SIZE) {
        if (entry->inode == 0) break;
        char *entry_name = get_entry_name(entry);
        if (entry->name_len == request->name_len &&
            memcmp(entry_name, request->name, request->name_len) == 0 &&
            entry->file_type == EXT2_FT_DIR) {
            *((uint32_t *)request->buf) = entry->inode;
            return 0;
        }
        offset += entry->rec_len;
        entry = get_directory_entry(&buffer, offset);
    }
    return 2;
}

// Membaca file sesuai request
int8_t read(struct EXT2DriverRequest request) {
    struct EXT2Inode parent_node;
    struct BlockBuffer buffer;
    uint32_t parent_bgd_index = inode_to_bgd(request.parent_inode);
    uint32_t parent_local_index = inode_to_local(request.parent_inode);
    struct EXT2BlockGroupDescriptorTable bgdt;
    read_blocks(&bgdt, 2, 1);
    uint32_t parent_inode_table_block = bgdt.table[parent_bgd_index].bg_inode_table;
    uint32_t parent_table_idx = parent_local_index / INODES_PER_TABLE;
    read_blocks(&buffer, parent_inode_table_block + parent_table_idx, 1);
    struct EXT2Inode *inodes = (struct EXT2Inode *)buffer.buf;
    parent_node = inodes[parent_local_index % INODES_PER_TABLE];
    if ((parent_node.i_mode & EXT2_S_IFDIR) == 0) return 4;
    read_blocks(&buffer, parent_node.i_block[0], 1);
    uint32_t offset = 0;
    struct EXT2DirectoryEntry *entry = get_directory_entry(&buffer, offset);
    uint32_t target_inode = 0;
    while (offset < BLOCK_SIZE) {
        if (entry->inode == 0) break;
        char *entry_name = get_entry_name(entry);
        if (entry->name_len == request.name_len &&
            memcmp(entry_name, request.name, request.name_len) == 0 &&
            entry->file_type == EXT2_FT_REG_FILE) {
            target_inode = entry->inode;
            break;
        }
        offset += entry->rec_len;
        entry = get_directory_entry(&buffer, offset);
    }
    if (target_inode == 0) return 3;
    uint32_t file_bgd_index = inode_to_bgd(target_inode);
    uint32_t file_local_index = inode_to_local(target_inode);
    uint32_t file_inode_table_block = bgdt.table[file_bgd_index].bg_inode_table;
    uint32_t file_table_idx = file_local_index / INODES_PER_TABLE;
    read_blocks(&buffer, file_inode_table_block + file_table_idx, 1);
    inodes = (struct EXT2Inode *)buffer.buf;
    struct EXT2Inode file_node = inodes[file_local_index % INODES_PER_TABLE];
    if ((file_node.i_mode & EXT2_S_IFREG) == 0) return 1;
    if (request.buffer_size < file_node.i_size) return 2;
    uint32_t bytes_read = 0;
    uint32_t blocks_needed = (file_node.i_size + BLOCK_SIZE - 1) / BLOCK_SIZE;
    for (uint32_t i = 0; i < 12 && i < blocks_needed; i++) {
        read_blocks(&buffer, file_node.i_block[i], 1);
        uint32_t bytes_to_copy = file_node.i_size - bytes_read;
        if (bytes_to_copy > BLOCK_SIZE) bytes_to_copy = BLOCK_SIZE;
        memcpy((uint8_t *)request.buf + bytes_read, buffer.buf, bytes_to_copy);
        bytes_read += bytes_to_copy;
        if (bytes_read >= file_node.i_size) break;
    }
    if (bytes_read < file_node.i_size && blocks_needed > 12) {
        struct BlockBuffer indirect_buffer;
        read_blocks(&indirect_buffer, file_node.i_block[12], 1);
        uint32_t *indirect_blocks = (uint32_t *)indirect_buffer.buf;
        for (uint32_t i = 0; i < BLOCK_SIZE / sizeof(uint32_t) && bytes_read < file_node.i_size; i++) {
            read_blocks(&buffer, indirect_blocks[i], 1);
            uint32_t bytes_to_copy = file_node.i_size - bytes_read;
            if (bytes_to_copy > BLOCK_SIZE) bytes_to_copy = BLOCK_SIZE;
            memcpy((uint8_t *)request.buf + bytes_read, buffer.buf, bytes_to_copy);
            bytes_read += bytes_to_copy;
        }
    }
    return 0;
}

// Menulis file atau direktori baru ke dalam parent directory
int8_t write(struct EXT2DriverRequest *request) {
    struct EXT2Inode parent_node;
    struct BlockBuffer buffer;
    uint32_t parent_bgd_index = inode_to_bgd(request->parent_inode);
    uint32_t parent_local_index = inode_to_local(request->parent_inode);
    struct EXT2BlockGroupDescriptorTable bgdt;
    read_blocks(&bgdt, 2, 1);
    uint32_t parent_inode_table_block = bgdt.table[parent_bgd_index].bg_inode_table;
    uint32_t parent_table_idx = parent_local_index / INODES_PER_TABLE;
    read_blocks(&buffer, parent_inode_table_block + parent_table_idx, 1);
    struct EXT2Inode *inodes = (struct EXT2Inode *)buffer.buf;
    parent_node = inodes[parent_local_index % INODES_PER_TABLE];
    if ((parent_node.i_mode & EXT2_S_IFDIR) == 0) return 2;
    read_blocks(&buffer, parent_node.i_block[0], 1);
    uint8_t *dir_ptr = buffer.buf;
    uint32_t offset = 0;
    size_t req_len = get_entry_record_len(request->name_len);
    struct EXT2DirectoryEntry *entry;
    uint16_t ideal, avail;
    bool found_space = false;
    // Find an entry whose rec_len can be split
    while (offset < BLOCK_SIZE) {
        entry = get_directory_entry(dir_ptr, offset);
        ideal = get_entry_record_len(entry->name_len);
        avail = entry->rec_len;
        if (avail >= ideal + req_len) {
            found_space = true;
            break;
        }
        offset += entry->rec_len;
    }
    if (!found_space) return -1;  // no space
    // Allocate new inode
    uint32_t new_inode = allocate_node();
    if (new_inode == 0) return -1;
    // Split the entry: shrink existing rec_len and set new entry in remaining space
    uint32_t new_offset = offset + ideal;
    struct EXT2DirectoryEntry *new_entry = get_directory_entry(dir_ptr, new_offset);
    // Set up new entry
    new_entry->inode = new_inode;
    new_entry->name_len = request->name_len;
    new_entry->file_type = request->buffer_size == 0 ? EXT2_FT_DIR : EXT2_FT_REG_FILE;
    new_entry->rec_len = avail - ideal;
    // Update original entry rec_len
    entry->rec_len = ideal;
    // Copy name
    char *name_ptr = get_entry_name(new_entry);
    memcpy(name_ptr, request->name, request->name_len);
    // Write directory block back
    write_blocks(&buffer, parent_node.i_block[0], 1);
    // Initialize new inode
    struct EXT2Inode new_node;
    memset(&new_node, 0, sizeof(new_node));
    if (request->buffer_size == 0) {
        init_directory_table(&new_node, new_inode, request->parent_inode);
        read_blocks(&bgdt, 2, 1);
        bgdt.table[parent_bgd_index].bg_used_dirs_count++;
        write_blocks(&bgdt, 2, 1);
    } else {
        new_node.i_mode = EXT2_S_IFREG;
        new_node.i_size = request->buffer_size;
        new_node.i_blocks = (request->buffer_size + BLOCK_SIZE - 1) / BLOCK_SIZE;
        allocate_node_blocks(request->buf, &new_node, inode_to_bgd(new_inode));
    }
    sync_node(&new_node, new_inode);
    return 0;
}