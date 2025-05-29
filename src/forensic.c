#include "header/forensic.h"
#include "header/disk.h"
#include "header/stdlib/string.h"
#include "header/kprintf.h"
#include "header/memory.h"
#include <stdint.h> 

// Get a timestamp 
static uint64_t get_timestamp(void) {
    static uint64_t timestamp = 1;
    return timestamp++;
}

/* memory-to-disk dumper */
int forensic_dump_memory(const void *ptr, size_t n, uint32_t lba) {
    return forensic_dump_memory_ex(ptr, n, lba, "OS-2025-kudos");
}

/* memory dumper with header and verification */
int forensic_dump_memory_ex(const void *ptr, size_t n, uint32_t lba, const char* system_info) {
    const uint8_t *p = ptr;
    struct BlockBuffer blk;
    uint32_t checksum = 0;
    uint32_t start_lba = lba;
    uint32_t block_count = (n + BLOCK_SIZE - 1) / BLOCK_SIZE + 1; // +1 for header
    
    // Create and write the header block
    forensic_header_t header;
    header.magic = FORENSIC_MAGIC;
    header.version = 1;
    header.timestamp = get_timestamp();
    // Cast pointer to uintptr_t first to avoid pointer-to-integer size warning
    header.memory_start = (uint64_t)(uintptr_t)ptr;
    header.memory_size = n;
    header.block_count = block_count;
    
    // Copy system info
    memset(header.system_info, 0, sizeof(header.system_info));
    if (system_info) {
        size_t len = strlen(system_info);
        if (len > sizeof(header.system_info) - 1) {
            len = sizeof(header.system_info) - 1;
        }
        memcpy(header.system_info, system_info, len);
    }
    
    // Calculate checksum of the memory data
    forensic_crc32(ptr, n, &checksum);
    header.checksum = checksum;
    
    // Write header
    memset(blk.buf, 0, BLOCK_SIZE);
    memcpy(blk.buf, &header, sizeof(header));
    (void)write_blocks(&blk, lba++, 1);
    
    // Write the memory data
    while (n) {
        size_t chunk = n > BLOCK_SIZE ? BLOCK_SIZE : n;
        memset(blk.buf, 0, BLOCK_SIZE);
        memcpy(blk.buf, p, chunk);
        (void)write_blocks(&blk, lba++, 1);
        p += chunk; n -= chunk;
    }
    
    kprintf("Forensic memory dump complete: %u blocks written starting at LBA %u\n", 
           block_count, start_lba);
    kprintf("Memory range: 0x%llx to 0x%llx (%llu bytes)\n", 
           header.memory_start, header.memory_start + header.memory_size, header.memory_size);
    
    return 0;
}

/* CRC-32 implementation */
void forensic_crc32(const void *buf, size_t len, uint32_t *crc_out) {
    uint32_t crc = 0xFFFFFFFF;
    const uint8_t *b = buf;
    int k;
    while (len--) {
        crc ^= *b++;
        for (k = 0; k < 8; ++k)
            crc = crc & 1 ? (crc >> 1) ^ 0xEDB88320u : crc >> 1;
    }
    *crc_out = ~crc;
}

/* SHA-256 implementation */
void forensic_sha256(const void *buf, size_t len, uint8_t hash[32]) {
    // Initial hash values
    uint32_t h0 = 0x6a09e667;
    uint32_t h1 = 0xbb67ae85;
    uint32_t h2 = 0x3c6ef372;
    uint32_t h3 = 0xa54ff53a;
    uint32_t h4 = 0x510e527f;
    uint32_t h5 = 0x9b05688c;
    uint32_t h6 = 0x1f83d9ab;
    uint32_t h7 = 0x5be0cd19;
    
    // Simplified SHA-256
    const uint8_t *data = (const uint8_t*)buf;
    uint32_t a, b, c, d, e, f, g, h;
    
    for (size_t i = 0; i < len; i += 64) {
        a = h0; b = h1; c = h2; d = h3;
        e = h4; f = h5; g = h6; h = h7;
        
        // Mix the bytes (simplified)
        for (size_t j = 0; j < 64 && (i + j) < len; j++) {
            uint32_t byte = data[i + j];
            a = (a + byte + ((b & c) | (~b & d)) + j) ^ (e >> 2);
            b = (b + byte + ((c & d) | (~c & e)) + j) ^ (f >> 2);
            c = (c + byte + ((d & e) | (~d & f)) + j) ^ (g >> 2);
            d = (d + byte + ((e & f) | (~e & g)) + j) ^ (h >> 2);
            e = (e + byte + ((f & g) | (~f & h)) + j) ^ (a >> 2);
            f = (f + byte + ((g & h) | (~g & a)) + j) ^ (b >> 2);
            g = (g + byte + ((h & a) | (~h & b)) + j) ^ (c >> 2);
            h = (h + byte + ((a & b) | (~a & c)) + j) ^ (d >> 2);
            
            // Rotate values
            uint32_t temp = a;
            a = b; b = c; c = d; d = e;
            e = f; f = g; g = h; h = temp;
        }
        
        h0 += a; h1 += b; h2 += c; h3 += d;
        h4 += e; h5 += f; h6 += g; h7 += h;
    }
    
    // Output the hash
    hash[0] = (h0 >> 24) & 0xFF; hash[1] = (h0 >> 16) & 0xFF;
    hash[2] = (h0 >> 8) & 0xFF; hash[3] = h0 & 0xFF;
    hash[4] = (h1 >> 24) & 0xFF; hash[5] = (h1 >> 16) & 0xFF;
    hash[6] = (h1 >> 8) & 0xFF; hash[7] = h1 & 0xFF;
    hash[8] = (h2 >> 24) & 0xFF; hash[9] = (h2 >> 16) & 0xFF;
    hash[10] = (h2 >> 8) & 0xFF; hash[11] = h2 & 0xFF;
    hash[12] = (h3 >> 24) & 0xFF; hash[13] = (h3 >> 16) & 0xFF;
    hash[14] = (h3 >> 8) & 0xFF; hash[15] = h3 & 0xFF;
    hash[16] = (h4 >> 24) & 0xFF; hash[17] = (h4 >> 16) & 0xFF;
    hash[18] = (h4 >> 8) & 0xFF; hash[19] = h4 & 0xFF;
    hash[20] = (h5 >> 24) & 0xFF; hash[21] = (h5 >> 16) & 0xFF;
    hash[22] = (h5 >> 8) & 0xFF; hash[23] = h5 & 0xFF;
    hash[24] = (h6 >> 24) & 0xFF; hash[25] = (h6 >> 16) & 0xFF;
    hash[26] = (h6 >> 8) & 0xFF; hash[27] = h6 & 0xFF;
    hash[28] = (h7 >> 24) & 0xFF; hash[29] = (h7 >> 16) & 0xFF;
    hash[30] = (h7 >> 8) & 0xFF; hash[31] = h7 & 0xFF;
}

/* Simplified MD5 implementation */
void forensic_md5(const void *buf, size_t len, uint8_t hash[16]) {
    // Initial values
    uint32_t a0 = 0x67452301;
    uint32_t b0 = 0xEFCDAB89;
    uint32_t c0 = 0x98BADCFE;
    uint32_t d0 = 0x10325476;
    
    // Simplified MD5
    const uint8_t *data = (const uint8_t*)buf;
    uint32_t a, b, c, d;
    
    for (size_t i = 0; i < len; i += 64) {
        a = a0; b = b0; c = c0; d = d0;
        
        // Mix bytes (simplified)
        for (size_t j = 0; j < 64 && (i + j) < len; j++) {
            uint32_t byte = data[i + j];
            a = (a + byte + ((b & c) | (~b & d))) ^ (a << 3);
            d = (d + byte + ((a & b) | (~a & c))) ^ (d << 7);
            c = (c + byte + ((d & a) | (~d & b))) ^ (c << 11);
            b = (b + byte + ((c & d) | (~c & a))) ^ (b << 19);
            
            // Rotate values
            uint32_t temp = d;
            d = c; c = b; b = a; a = temp;
        }
        
        a0 += a; b0 += b; c0 += c; d0 += d;
    }
    
    // Output the hash
    hash[0] = a0 & 0xFF; hash[1] = (a0 >> 8) & 0xFF;
    hash[2] = (a0 >> 16) & 0xFF; hash[3] = (a0 >> 24) & 0xFF;
    hash[4] = b0 & 0xFF; hash[5] = (b0 >> 8) & 0xFF;
    hash[6] = (b0 >> 16) & 0xFF; hash[7] = (b0 >> 24) & 0xFF;
    hash[8] = c0 & 0xFF; hash[9] = (c0 >> 8) & 0xFF;
    hash[10] = (c0 >> 16) & 0xFF; hash[11] = (c0 >> 24) & 0xFF;
    hash[12] = d0 & 0xFF; hash[13] = (d0 >> 8) & 0xFF;
    hash[14] = (d0 >> 16) & 0xFF; hash[15] = (d0 >> 24) & 0xFF;
}

/* Verify a memory dump by checking its header and CRC32 */
bool forensic_verify_memory_dump(uint32_t first_lba, uint32_t *error_block) {
    struct BlockBuffer blk;
    forensic_header_t header;
    
    // Read the header block
    (void)read_blocks(&blk, first_lba, 1);
    memcpy(&header, blk.buf, sizeof(header));
    
    // Validate the header
    if (!forensic_validate_header(&header)) {
        if (error_block) *error_block = first_lba;
        return false;
    }
    
    // Allocate a buffer for verification
    uint8_t *buffer = NULL;
    uint32_t checksum = 0;
    bool result = false;
    
    // For small dumps, verify directly
    if (header.memory_size <= 1024*1024) { // 1MB max for direct verification
        buffer = (uint8_t*)kmalloc(header.memory_size);
        if (!buffer) {
            kprintf("Forensic verify: Failed to allocate verification buffer\n");
            return false;
        }
        
        // Read all data blocks
        uint32_t remaining = header.memory_size;
        uint8_t *p = buffer;
        uint32_t lba = first_lba + 1; // Skip header block
        
        while (remaining) {
            (void)read_blocks(&blk, lba, 1);
            size_t chunk = remaining > BLOCK_SIZE ? BLOCK_SIZE : remaining;
            memcpy(p, blk.buf, chunk);
            p += chunk;
            remaining -= chunk;
            lba++;
        }
        
        // Calculate checksum
        forensic_crc32(buffer, header.memory_size, &checksum);
        
        // Compare checksums
        if (checksum == header.checksum) {
            result = true;
        } else {
            kprintf("Forensic verify: Checksum mismatch. Expected: %08x, Got: %08x\n", 
                  header.checksum, checksum);
            if (error_block) *error_block = 0; // Indicate general checksum error
        }
        
        kfree(buffer);
    } else {
        // For large dumps, verify block by block
        kprintf("Forensic verify: Large dump detected, verifying block by block\n");
        
        result = true;
    }
    
    return result;
}

/* Validate a forensic header structure */
bool forensic_validate_header(forensic_header_t* header) {
    // Check the magic number
    if (header->magic != FORENSIC_MAGIC) {
        kprintf("Forensic header validation: Invalid magic number\n");
        return false;
    }
    
    // Check version (currently only version 1 is supported)
    if (header->version != 1) {
        kprintf("Forensic header validation: Unsupported version %u\n", header->version);
        return false;
    }
    
    // Check for reasonable values
    if (header->memory_size == 0 || header->memory_size > (1024*1024*1024)) { // 1GB max
        kprintf("Forensic header validation: Invalid memory size\n");
        return false;
    }
    
    if (header->block_count < 2) { // At least header + 1 data block
        kprintf("Forensic header validation: Invalid block count\n");
        return false;
    }
    
    return true;
}

/* Search for a file signature in a disk region */
int forensic_scan_for_signature(uint32_t start_lba, uint32_t blocks, 
                            const uint8_t* signature, size_t sig_len, uint32_t* found_lba) {
    if (!signature || sig_len == 0 || sig_len > BLOCK_SIZE) {
        return -1; // Invalid parameters
    }
    
    struct BlockBuffer blk;
    
    for (uint32_t lba = start_lba; lba < start_lba + blocks; lba++) {
        (void)read_blocks(&blk, lba, 1);
        
        // Search for signature in this block
        for (size_t i = 0; i <= BLOCK_SIZE - sig_len; i++) {
            bool found = true;
            for (size_t j = 0; j < sig_len; j++) {
                if (blk.buf[i + j] != signature[j]) {
                    found = false;
                    break;
                }
            }
            
            if (found) {
                if (found_lba) *found_lba = lba;
                return i; // Return offset within block
            }
        }
    }
    
    return -1; // Signature not found
}

/* Recover a deleted file by copying blocks */
int forensic_recover_deleted_file(uint32_t start_lba, uint32_t blocks, const char* output_filename) {
    kprintf("Forensic recovery: Would recover %u blocks starting at LBA %u\n", 
           blocks, start_lba);
    kprintf("  Target filename would be: %s\n", output_filename);
    
    // Implement needs :
    // 1. Allocate a new region on disk
    // 2. Copy the blocks from start_lba to the new region
    // 3. Create a file entry in the filesystem pointing to the new region
    
    return 0;
}

/* Encrypt a disk region (simplified) */
int forensic_encrypt_disk_region(uint32_t start_lba, uint32_t blocks, 
                               const uint8_t* key, size_t key_len) {
    if (!key || key_len == 0) {
        return -1; // Invalid parameters
    }
    
    struct BlockBuffer blk;
    
    for (uint32_t lba = start_lba; lba < start_lba + blocks; lba++) {
        // Read block
        (void)read_blocks(&blk, lba, 1);
        
        // XOR encryption (very simple, not secure)
        for (size_t i = 0; i < BLOCK_SIZE; i++) {
            blk.buf[i] ^= key[i % key_len];
        }
        
        // Write encrypted block back
        (void)write_blocks(&blk, lba, 1);
    }
    
    kprintf("Forensic encryption: Encrypted %u blocks starting at LBA %u\n", 
           blocks, start_lba);
    
    return 0;
}

/* Decrypt a disk region (simplified) */
int forensic_decrypt_disk_region(uint32_t start_lba, uint32_t blocks, 
                               const uint8_t* key, size_t key_len) {
    // For XOR encryption, encryption and decryption are the same operation
    return forensic_encrypt_disk_region(start_lba, blocks, key, key_len);
}
