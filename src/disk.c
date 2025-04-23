#include "header/disk.h"
#include "header/portio.h"

static void ATA_busy_wait() {
    while (in(ATA_PORT_STATUS) & ATA_STATUS_BSY);
}

static void ATA_DRQ_wait() {
    while (!(in(ATA_PORT_STATUS) & ATA_STATUS_DRQ));
}

void read_blocks(void *ptr, uint32_t logical_block_address, uint8_t block_count) {
    ATA_busy_wait();

    out(ATA_PORT_DRIVE_HEAD, 0xE0 | ((logical_block_address >> 24) & 0x0F));

    out(ATA_PORT_SECTOR_COUNT, block_count);

    out(ATA_PORT_LBA_LOW,  (uint8_t) logical_block_address);
    out(ATA_PORT_LBA_MID,  (uint8_t) (logical_block_address >> 8));
    out(ATA_PORT_LBA_HIGH, (uint8_t) (logical_block_address >> 16));

    out(ATA_PORT_COMMAND, ATA_CMD_READ_PIO);

    uint16_t *target = (uint16_t*) ptr;
    for (uint32_t i = 0; i < block_count; i++) {
        ATA_busy_wait();
        ATA_DRQ_wait();

        for (uint32_t j = 0; j < HALF_BLOCK_SIZE; j++) {
            target[j] = in16(ATA_PORT_DATA);
        }
        target += HALF_BLOCK_SIZE;
    }
}

void write_blocks(const void *ptr, uint32_t logical_block_address, uint8_t block_count) {
    ATA_busy_wait();

    out(ATA_PORT_DRIVE_HEAD, 0xE0 | ((logical_block_address >> 24) & 0x0F));

    out(ATA_PORT_SECTOR_COUNT, block_count);

    out(ATA_PORT_LBA_LOW,  (uint8_t) logical_block_address);
    out(ATA_PORT_LBA_MID,  (uint8_t) (logical_block_address >> 8));
    out(ATA_PORT_LBA_HIGH, (uint8_t) (logical_block_address >> 16));

    out(ATA_PORT_COMMAND, ATA_CMD_WRITE_PIO);

    const uint16_t *source = (const uint16_t*) ptr;
    for (uint32_t i = 0; i < block_count; i++) {
        ATA_busy_wait();
        ATA_DRQ_wait();

        for (uint32_t j = 0; j < HALF_BLOCK_SIZE; j++) {
            out16(ATA_PORT_DATA, source[j]);
        }
        source += HALF_BLOCK_SIZE;
    }

    out(ATA_PORT_COMMAND, ATA_CMD_CACHE_FLUSH);
    ATA_busy_wait();
}