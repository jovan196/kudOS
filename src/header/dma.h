#ifndef _DMA_H_
#define _DMA_H_

#include <stdint.h>
#include <stdbool.h>

// Define base kernel virtual address
#define KERNEL_VIRTUAL_BASE 0xC0000000

// DMA channels
#define DMA_CHANNEL_0       0
#define DMA_CHANNEL_1       1
#define DMA_CHANNEL_2       2
#define DMA_CHANNEL_3       3
#define DMA_CHANNEL_4       4
#define DMA_CHANNEL_5       5
#define DMA_CHANNEL_6       6
#define DMA_CHANNEL_7       7

// DMA registers for first DMA controller (channels 0-3)
#define DMA1_STATUS_REG     0x08
#define DMA1_COMMAND_REG    0x08
#define DMA1_REQUEST_REG    0x09
#define DMA1_MASK_REG       0x0A
#define DMA1_MODE_REG       0x0B
#define DMA1_CLEAR_FF_REG   0x0C
#define DMA1_TEMP_REG       0x0D
#define DMA1_RESET_REG      0x0D
#define DMA1_CLEAR_MASK_REG 0x0E
#define DMA1_MASK_ALL_REG   0x0F

// DMA registers for second DMA controller (channels 4-7)
#define DMA2_STATUS_REG     0xD0
#define DMA2_COMMAND_REG    0xD0
#define DMA2_REQUEST_REG    0xD2
#define DMA2_MASK_REG       0xD4
#define DMA2_MODE_REG       0xD6
#define DMA2_CLEAR_FF_REG   0xD8
#define DMA2_TEMP_REG       0xDA
#define DMA2_RESET_REG      0xDA
#define DMA2_CLEAR_MASK_REG 0xDC
#define DMA2_MASK_ALL_REG   0xDE

// Transfer modes
#define DMA_MODE_READ       0x44  // I/O to memory, no auto
#define DMA_MODE_WRITE      0x48  // Memory to I/O, no auto
#define DMA_MODE_CASCADE    0xC0  // For cascading controllers

// Function prototypes
void dma_init(void);
bool dma_channel_initialize(uint8_t channel);
bool dma_set_address(uint8_t channel, void* address, uint16_t count, bool read);
void dma_start(uint8_t channel);
void dma_stop(uint8_t channel);
bool dma_channel_ready(uint8_t channel);

// Legacy function
void dma_memcpy(void *dst, const void *src, uint32_t byte_cnt);

#endif
