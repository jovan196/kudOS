#include "header/disk.h"
#include "header/portio.h"
#include <stdbool.h>
#include <stdint.h>

static inline void io_delay(void) { io_wait(); }

// static void ATA_busy_wait() {
//     while (in(ATA_PORT_STATUS) & ATA_STATUS_BSY);
// }

// static void ATA_DRQ_wait() {
//     while (!(in(ATA_PORT_STATUS) & ATA_STATUS_DRQ));
// }

static bool ATA_wait_not_busy(uint32_t ms){
    uint32_t tick = 0;
    while(in(ATA_PORT_STATUS) & ATA_STATUS_BSY){
        if(tick++ > ms*1000) return false;   // tiap loop ≈1 µs
        io_delay();
    }
    return true;
}
static bool ATA_wait_drq_ok(void)
{
    uint8_t st = in(ATA_PORT_STATUS);
    if (st & (ATA_STATUS_ERR | ATA_STATUS_DF)) return false;
    return (st & ATA_STATUS_DRQ) != 0;
}

static bool ATA_check_error(void) {return (in(ATA_PORT_STATUS) & (ATA_STATUS_ERR|ATA_STATUS_DF)) == 0; }

int32_t read_blocks(void *ptr, uint32_t lba, uint8_t cnt) {
    uint16_t *target = (uint16_t *)ptr;

    while (cnt) {
        uint8_t chunk = cnt;

        if (!ATA_wait_not_busy(100)) return -1;               /* BSY timeout */

        out(ATA_PORT_DRIVE_HEAD, 0xE0 | ((lba >> 24) & 0x0F));
        out(ATA_PORT_SECTOR_COUNT, chunk);
        out(ATA_PORT_LBA_LOW , (uint8_t) lba      );
        out(ATA_PORT_LBA_MID , (uint8_t)(lba>> 8));
        out(ATA_PORT_LBA_HIGH, (uint8_t)(lba>>16));
        out(ATA_PORT_COMMAND , ATA_CMD_READ_PIO);

        for (uint8_t blk = 0; blk < chunk; ++blk) {
            if (!ATA_wait_not_busy(100) || !ATA_wait_drq_ok()) return -2;

            for (uint16_t w = 0; w < HALF_BLOCK_SIZE; ++w)
                *target++ = in16(ATA_PORT_DATA);
        }

        lba += chunk;
        cnt -= chunk;
    }
    return 0;
}

int write_blocks(const void *ptr, uint32_t lba, uint8_t cnt) {
   const uint16_t *src = (const uint16_t *)ptr;

    while (cnt) {
        uint8_t chunk = cnt;

        if (!ATA_wait_not_busy(100)) return -1;

        out(ATA_PORT_DRIVE_HEAD, 0xE0 | ((lba >> 24) & 0x0F));
        out(ATA_PORT_SECTOR_COUNT, chunk);
        out(ATA_PORT_LBA_LOW , (uint8_t) lba      );
        out(ATA_PORT_LBA_MID , (uint8_t)(lba>> 8));
        out(ATA_PORT_LBA_HIGH, (uint8_t)(lba>>16));
        out(ATA_PORT_COMMAND , ATA_CMD_WRITE_PIO);

        for (uint8_t blk = 0; blk < chunk; ++blk) {
            if (!ATA_wait_not_busy(100) || !ATA_wait_drq_ok()) return -2;

            for (uint16_t w = 0; w < HALF_BLOCK_SIZE; ++w)
                out16(ATA_PORT_DATA, *src++);
        }

        /* flush & wait */
        out(ATA_PORT_COMMAND, ATA_CMD_CACHE_FLUSH);
        if (!ATA_wait_not_busy(100) || !ATA_check_error()) return -3;

        lba += chunk;
        cnt -= chunk;
    }
    return 0;
}
