#include "header/forensic.h"
#include "header/disk.h"
#include "header/stdlib/string.h"

/* Very small, blocking memory-to-disk dumper */
int forensic_dump_memory(const void *ptr, size_t n, uint32_t lba) {
    const uint8_t *p = ptr;
    struct BlockBuffer blk;
    while (n) {
        size_t chunk = n > BLOCK_SIZE ? BLOCK_SIZE : n;
        memset(blk.buf, 0, BLOCK_SIZE);
        memcpy(blk.buf, p, chunk);
        write_blocks(&blk, lba++, 1);
        p += chunk; n -= chunk;
    }
    return 0;
}

/* Tiny CRC-32 */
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
