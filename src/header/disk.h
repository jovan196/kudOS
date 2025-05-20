#ifndef _DISK_H
#define _DISK_H

#include <stdint.h>

#define BLOCK_SIZE 512  
// Block buffer structure
struct BlockBuffer {
    uint8_t buf[BLOCK_SIZE];  
};

// ATA Status Register Flags
#define ATA_STATUS_BSY  0x80 // Busy
#define ATA_STATUS_RDY  0x40 // Drive Ready
#define ATA_STATUS_DF   0x20 // Drive Write Fault
#define ATA_STATUS_DSC  0x10 // Drive Seek Complete
#define ATA_STATUS_DRQ  0x08 // Data Request Ready
#define ATA_STATUS_CORR 0x04 // Corrected Data
#define ATA_STATUS_IDX  0x02 // Index
#define ATA_STATUS_ERR  0x01 // Error

// ATA Command Register Commands
#define ATA_CMD_READ_PIO        0x20
#define ATA_CMD_WRITE_PIO       0x30
#define ATA_CMD_READ_DMA        0xC8
#define ATA_CMD_WRITE_DMA       0xCA
#define ATA_CMD_CACHE_FLUSH     0xE7
#define ATA_CMD_PACKET          0xA0
#define ATA_CMD_IDENTIFY_PACKET 0xA1
#define ATA_CMD_IDENTIFY        0xEC

// ATA Register Ports (Primary ATA bus, IO Base 0x1F0)
#define ATA_PORT_DATA           0x1F0
#define ATA_PORT_ERROR          0x1F1 // Read Only
#define ATA_PORT_FEATURES       0x1F1 // Write Only
#define ATA_PORT_SECTOR_COUNT   0x1F2
#define ATA_PORT_LBA_LOW        0x1F3
#define ATA_PORT_LBA_MID        0x1F4
#define ATA_PORT_LBA_HIGH       0x1F5
#define ATA_PORT_DRIVE_HEAD     0x1F6
#define ATA_PORT_STATUS         0x1F7 // Read Only
#define ATA_PORT_COMMAND        0x1F7 // Write Only

// Constants
#define HALF_BLOCK_SIZE  (BLOCK_SIZE / 2) // Size in words (16-bit)

/**
 * @brief Read blocks from the primary ATA drive using PIO mode.
 * 
 * @param ptr                   Pointer to the buffer where data will be stored.
 * @param logical_block_address The starting LBA address to read from.
 * @param block_count           The number of blocks (512 bytes each) to read.
 */
void read_blocks(void *ptr, uint32_t logical_block_address, uint8_t block_count);

/**
 * @brief Write blocks to the primary ATA drive using PIO mode.
 * 
 * @param ptr                   Pointer to the buffer containing data to write.
 * @param logical_block_address The starting LBA address to write to.
 * @param block_count           The number of blocks (512 bytes each) to write.
 */
void write_blocks(const void *ptr, uint32_t logical_block_address, uint8_t block_count);

#endif // _DISK_H