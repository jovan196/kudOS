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

// DMA count registers
static const uint16_t DMA_COUNT_REGISTERS[8] = {
    0x01,   // Channel 0
    0x03,   // Channel 1
    0x05,   // Channel 2
    0x07,   // Channel 3
    0xC2,   // Channel 4
    0xC6,   // Channel 5
    0xCA,   // Channel 6
    0xCE    // Channel 7
};

void dma_init(void) {
    // Reset the first DMA controller (channels 0-3)
    out(DMA1_RESET_REG, 0xFF);
    
    // Reset the second DMA controller (channels 4-7)
    out(DMA2_RESET_REG, 0xFF);
    
    // Unmask all channels on both controllers
    out(DMA1_CLEAR_MASK_REG, 0x00);
    out(DMA2_CLEAR_MASK_REG, 0x00);
    
    printf("DMA controllers initialized\n");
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
    if (channel > 7) {
        return false;
    }
    
    // Get physical address (we're in identity mapping for now)
    uint32_t phys_addr = (uint32_t)address;
    
    // Check boundary constraints (64K boundary for 8-bit channels, 128K for 16-bit)
    if (channel <= 3) {
        // 8-bit DMA channels
        uint32_t boundary = phys_addr + count;
        if ((phys_addr & 0xFFFF0000) != (boundary & 0xFFFF0000)) {
            // Crossing a 64K boundary
            return false;
        }
    } else {
        // 16-bit DMA channels
        uint32_t boundary = phys_addr + (count * 2);
        if ((phys_addr & 0xFFFE0000) != (boundary & 0xFFFE0000)) {
            // Crossing a 128K boundary
            return false;
        }
        
        // Adjust for 16-bit channels (count is in words)
        phys_addr >>= 1;
        count >>= 1;
    }
    
    // Set mode (read or write)
    uint8_t mode = read ? DMA_MODE_READ : DMA_MODE_WRITE;
    if (channel <= 3) {
        out(DMA1_MODE_REG, mode | channel);
    } else {
        out(DMA2_MODE_REG, mode | (channel & 3));
    }
    
    // Reset flip-flop for the right controller
    if (channel <= 3) {
        out(DMA1_CLEAR_FF_REG, 0xFF);
    } else {
        out(DMA2_CLEAR_FF_REG, 0xFF);
    }
    
    // Write address (low byte, then high byte)
    out(DMA_ADDR_REGISTERS[channel], phys_addr & 0xFF);
    out(DMA_ADDR_REGISTERS[channel], (phys_addr >> 8) & 0xFF);
    
    // Write page register (bits 16-23 of address)
    out(DMA_PAGE_REGISTERS[channel], (phys_addr >> 16) & 0xFF);
    
    // Reset flip-flop again
    if (channel <= 3) {
        out(DMA1_CLEAR_FF_REG, 0xFF);
    } else {
        out(DMA2_CLEAR_FF_REG, 0xFF);
    }
    
    // Write count (low byte, then high byte) - actual count is count+1
    out(DMA_COUNT_REGISTERS[channel], (count - 1) & 0xFF);
    out(DMA_COUNT_REGISTERS[channel], ((count - 1) >> 8) & 0xFF);
    
    return true;
}

void dma_start(uint8_t channel) {
    if (channel <= 3) {
        out(DMA1_MASK_REG, channel & ~0x4); // Clear mask bit
    } else {
        out(DMA2_MASK_REG, (channel & 3) & ~0x4);
    }
}

void dma_stop(uint8_t channel) {
    if (channel <= 3) {
        out(DMA1_MASK_REG, channel | 0x4); // Set mask bit
    } else {
        out(DMA2_MASK_REG, (channel & 3) | 0x4);
    }
}

bool dma_channel_ready(uint8_t channel) {
    uint8_t status;
    
    if (channel <= 3) {
        status = in(DMA1_STATUS_REG);
    } else {
        status = in(DMA2_STATUS_REG);
        channel &= 3;
    }
    
    // Check if the channel has reached terminal count
    return (status & (1 << channel)) != 0;
}

// Legacy function - kept for compatibility
void dma_memcpy(void *dst, const void *src, uint32_t n) {
    // Check if we can use DMA for this transfer
    if (n > 1024) {
        // Try to use DMA for larger transfers
        bool success = false;
        uint8_t channel = DMA_CHANNEL_1; // Channel 1 is often available
        
        dma_channel_initialize(channel);
        
        // For simplicity in this example, we'll just fall back to manual copy
        // if DMA setup fails - in a real implementation, you'd handle this better
        if (dma_set_address(channel, dst, n, true)) {
            dma_start(channel);
            
            // In a real system, you'd wait for completion or use interrupts
            // For now, just do a busy wait
            while (!dma_channel_ready(channel)) {
                // Wait for completion
            }
            
            dma_stop(channel);
            success = true;
        }
        
        if (success) {
            return;
        }
        // Fall back to manual copy if DMA failed
    }
    
    // Manual byte-by-byte copy (fallback)
    uint8_t *d = (uint8_t*)dst;
    const uint8_t *s = (const uint8_t*)src;
    while (n--) *d++ = *s++;
}
