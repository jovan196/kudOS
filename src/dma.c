#include "header/dma.h"
#include "header/portio.h"
#include "header/kprintf.h"

// DMA page registers
static const uint16_t DMA_PAGE_REGISTERS[8] = {
    0x87,   // Channel 0
    0x83,   // Channel 1
    0x81,   // Channel 2
    0x82,   // Channel 3
    0x8F,   // Channel 4
    0x8B,   // Channel 5
    0x89,   // Channel 6
    0x8A    // Channel 7
};

// DMA mask registers 
static const uint16_t DMA_MASK_REGISTERS[8] = {
    DMA1_MASK_REG,   // Channel 0
    DMA1_MASK_REG,   // Channel 1 
    DMA1_MASK_REG,   // Channel 2
    DMA1_MASK_REG,   // Channel 3
    DMA2_MASK_REG,   // Channel 4
    DMA2_MASK_REG,   // Channel 5
    DMA2_MASK_REG,   // Channel 6
    DMA2_MASK_REG    // Channel 7
};

// DMA address registers
static const uint16_t DMA_ADDR_REGISTERS[8] = {
    0x00,   // Channel 0
    0x02,   // Channel 1
    0x04,   // Channel 2
    0x06,   // Channel 3
    0xC0,   // Channel 4
    0xC4,   // Channel 5
    0xC8,   // Channel 6
    0xCC    // Channel 7
};

// Initialize DMA controllers
void dma_init(void) {
    // Reset the first DMA controller (channels 0-3)
    out(DMA1_RESET_REG, 0xFF);
    
    // Reset the second DMA controller (channels 4-7)
    out(DMA2_RESET_REG, 0xFF);
    
    // Unmask all channels on both controllers
    out(DMA1_CLEAR_MASK_REG, 0x00);
    out(DMA2_CLEAR_MASK_REG, 0x00);
}

bool dma_channel_initialize(uint8_t channel) {
    if (channel > 7) {
        return false;
    }
    
    // Mask the channel to stop any transfers
    if (channel <= 3) {
        out(DMA1_MASK_REG, channel | 0x4);
    } else {
        out(DMA2_MASK_REG, (channel & 3) | 0x4);
    }
    
    return true;
}

bool dma_set_address(uint8_t channel, void* address, uint16_t count, bool read) {
    // Convert virtual address to physical
    uint32_t phys_addr = ((uint32_t)address - KERNEL_VIRTUAL_BASE);
    uint32_t end_addr = phys_addr + count - 1;
    
    // Validate DMA boundary constraints
    if (channel <= 3) {
        // First DMA controller (8-bit transfers)
        if (phys_addr > 0xFFFFFF) { // 24-bit address limit 
            kprintf("DMA Error: Address 0x%x exceeds 24-bit limit\n", phys_addr);
            return false;
        }
        // Check 64K boundary crossing
        if ((phys_addr & 0xFFFF0000) != (end_addr & 0xFFFF0000)) {
            kprintf("DMA Error: Transfer would cross 64K boundary\n");
            return false;
        }
    } else {
        // Second DMA controller (16-bit transfers)
        if (phys_addr > 0xFFFFFFFF) { // 32-bit address limit
            kprintf("DMA Error: Address 0x%x exceeds 32-bit limit\n", phys_addr);
            return false;
        }
        // Check 128K boundary crossing for 16-bit channels
        if ((phys_addr & 0xFFFE0000) != (end_addr & 0xFFFE0000)) {
            kprintf("DMA Error: Transfer would cross 128K boundary\n");
            return false;
        }
    }
    
    // Clear byte pointer flip-flop
    if (channel <= 3) {
        out(DMA1_CLEAR_FF_REG, 0);
    } else {
        out(DMA2_CLEAR_FF_REG, 0);
    }
    
    // Write transfer count (subtract 1 as DMA counts from 0)
    uint16_t dma_count = count - 1;
    out(DMA_ADDR_REGISTERS[channel], dma_count & 0xFF);       // Low byte
    out(DMA_ADDR_REGISTERS[channel], (dma_count >> 8) & 0xFF); // High byte
    
    // Write address
    out(DMA_ADDR_REGISTERS[channel], phys_addr & 0xFF);         // Low byte
    out(DMA_ADDR_REGISTERS[channel], (phys_addr >> 8) & 0xFF);  // Mid byte
    out(DMA_PAGE_REGISTERS[channel], (phys_addr >> 16) & 0xFF); // High byte (page)
    
    // Set transfer mode
    uint8_t mode = (read ? 0x44 : 0x48) | // Single transfer, autoinit off
                   (channel & 3);          // Channel number (0-3)
    
    if (channel <= 3) {
        out(DMA1_MODE_REG, mode);
    } else {
        out(DMA2_MODE_REG, mode | ((channel & 3) << 2));
    }
    
    return true;
}

void dma_start(uint8_t channel) {
    // Clear mask bit to enable the channel
    if (channel <= 3) {
        out(DMA1_MASK_REG, channel & 0x03);
    } else {
        out(DMA2_MASK_REG, channel & 0x03);
    }
}

void dma_stop(uint8_t channel) {
    // Set mask bit to disable the channel 
    if (channel <= 3) {
        out(DMA1_MASK_REG, channel | 0x04);
    } else {
        out(DMA2_MASK_REG, channel | 0x04);
    }
}

void dma_memcpy(void *dst, const void *src, uint32_t byte_cnt) {
    if (!dst || !src || byte_cnt == 0) {
        return;
    }
    
    // Use channel 1 for testing (8-bit transfers)
    uint8_t channel = DMA_CHANNEL_1;
    
    // Mask the channel using DMA_MASK_REGISTERS
    out(DMA_MASK_REGISTERS[channel], channel | 0x4);
    
    if (!dma_channel_initialize(channel)) {
        return;
    }
    
    // Configure source address and count
    if (!dma_set_address(channel, (void*)src, (uint16_t)byte_cnt, true)) {
        return;
    }
    
    // Start transfer 
    dma_start(channel);
    
    // Simulate the transfer
    for (uint32_t i = 0; i < byte_cnt; i++) {
        ((uint8_t*)dst)[i] = ((const uint8_t*)src)[i];
    }
    
    // Stop the transfer using DMA_MASK_REGISTERS
    out(DMA_MASK_REGISTERS[channel], channel | 0x4);
}
