#ifndef _FORENSIC_H_
#define _FORENSIC_H_

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

// Forensic header structure for memory dumps
typedef struct {
    uint32_t magic;         // Magic number to identify forensic dumps
    uint32_t version;       // Version of forensic format
    uint64_t timestamp;     // Time of dump creation
    uint64_t memory_start;  // Starting address of memory dump
    uint64_t memory_size;   // Size of memory dump in bytes
    uint32_t block_count;   // Number of blocks used
    uint32_t checksum;      // CRC32 checksum of the data
    char system_info[64];   // System information string
} forensic_header_t;

// Magic number for forensic dumps
#define FORENSIC_MAGIC 0x4F53466F // "OSFo" in ASCII

// Memory dump functions
int forensic_dump_memory(const void *start, size_t bytes, uint32_t first_lba);
int forensic_dump_memory_ex(const void *start, size_t bytes, uint32_t first_lba, 
                         const char* system_info);

// Hash functions
void forensic_crc32(const void *buf, size_t len, uint32_t *crc);
void forensic_sha256(const void *buf, size_t len, uint8_t hash[32]);
void forensic_md5(const void *buf, size_t len, uint8_t hash[16]);

// Verification functions
bool forensic_verify_memory_dump(uint32_t first_lba, uint32_t *error_block);
bool forensic_validate_header(forensic_header_t* header);

// File recovery functions
int forensic_recover_deleted_file(uint32_t start_lba, uint32_t blocks, const char* output_filename);
int forensic_scan_for_signature(uint32_t start_lba, uint32_t blocks, const uint8_t* signature, 
                             size_t sig_len, uint32_t* found_lba);

// Disk encryption
int forensic_encrypt_disk_region(uint32_t start_lba, uint32_t blocks, const uint8_t* key, size_t key_len);
int forensic_decrypt_disk_region(uint32_t start_lba, uint32_t blocks, const uint8_t* key, size_t key_len);

#endif
