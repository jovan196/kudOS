#include "header/memory.h"
#include "header/kprintf.h"
#include <stddef.h>  
#include <stdint.h> 

// Memory statistics
static uint64_t total_memory = 0;
static uint64_t used_memory = 0;
static uint64_t free_memory = 0;

// Simple bitmap allocator
#define MEMORY_BITMAP_SIZE 131072 // 4GB / 4KB = 1M bits, 131072 bytes
static uint8_t memory_bitmap[MEMORY_BITMAP_SIZE];
static uint32_t bitmap_entries = 0;

// Initializes memory management based on BIOS/bootloader memory map
void memory_init(memory_map_entry_t* mmap, uint32_t mmap_entries) {
    // Initialize bitmap to all allocated (1 means allocated)
    for (uint32_t i = 0; i < MEMORY_BITMAP_SIZE; i++) {
        memory_bitmap[i] = 0xFF;
    }
    
    // Process memory map entries
    for (uint32_t i = 0; i < mmap_entries; i++) {
        if (mmap[i].type == MEMORY_TYPE_USABLE) {
            total_memory += mmap[i].length;
            free_memory += mmap[i].length;
            
            // Mark usable memory as free in bitmap
            uint64_t start_frame = mmap[i].base_addr / 4096;
            uint64_t end_frame = (mmap[i].base_addr + mmap[i].length) / 4096;
            
            for (uint64_t frame = start_frame; frame < end_frame; frame++) {
                uint32_t byte_index = frame / 8;
                uint8_t bit_index = frame % 8;
                
                // Skip if out of range
                if (byte_index >= MEMORY_BITMAP_SIZE) continue;
                
                // Mark as free (0)
                memory_bitmap[byte_index] &= ~(1 << bit_index);
                bitmap_entries++;
            }
        }
    }
    
    printf("Memory initialized: %llu MB total, %llu MB free\n", 
           total_memory / (1024*1024), free_memory / (1024*1024));
}

// Simple page allocator (4KB pages)
void* memory_alloc(uint32_t size) {
    if (size == 0 || size > free_memory) return NULL;
    
    // Calculate number of frames needed
    uint32_t frames_needed = (size + 4095) / 4096; // Round up
    
    // Make sure we have enough frames available
    if (frames_needed * 4096 > free_memory) {
        printf("Memory allocation failed: requested %u bytes, only %llu free\n", 
               size, free_memory);
        return NULL;
    }
    
    uint32_t frames_found = 0;
    uint32_t start_frame = 0;
    
    // Find contiguous free frames
    for (uint32_t i = 0; i < bitmap_entries; i++) {
        uint32_t byte_index = i / 8;
        uint8_t bit_index = i % 8;
        
        // Check if frame is free
        if (!(memory_bitmap[byte_index] & (1 << bit_index))) {
            if (frames_found == 0) {
                start_frame = i;
            }
            frames_found++;
            
            if (frames_found == frames_needed) {
                // Mark frames as used
                for (uint32_t j = 0; j < frames_needed; j++) {
                    uint32_t frame = start_frame + j;
                    uint32_t byte_idx = frame / 8;
                    uint8_t bit_idx = frame % 8;
                    memory_bitmap[byte_idx] |= (1 << bit_idx);
                }
                
                used_memory += frames_needed * 4096;
                free_memory -= frames_needed * 4096;
                
                // Map to kernel virtual address space - assuming kernel is loaded at 3GB mark
                #define KERNEL_VIRTUAL_BASE 0xC0000000
                return (void*)(KERNEL_VIRTUAL_BASE + (start_frame * 4096));
            }
        } else {
            frames_found = 0;
        }
    }
    
    return NULL; // No memory available
}

void memory_free(void* ptr) {
    // Convert virtual address back to physical frame number
    uint64_t frame = ((uint64_t)(uintptr_t)ptr - KERNEL_VIRTUAL_BASE) / 4096;
    
    // Mark frame as free
    uint32_t byte_index = frame / 8;
    uint8_t bit_index = frame % 8;
    
    // Check if already free
    if (!(memory_bitmap[byte_index] & (1 << bit_index))) {
        return; // Double free
    }
    
    memory_bitmap[byte_index] &= ~(1 << bit_index);
    used_memory -= 4096;
    free_memory += 4096;
}

uint64_t memory_get_total() {
    return total_memory;
}

uint64_t memory_get_used() {
    return used_memory;
}

uint64_t memory_get_free() {
    return free_memory;
}

void memory_dump_stats() {
    printf("Memory Statistics:\n");
    printf("  Total: %llu bytes (%llu MB)\n", total_memory, total_memory / (1024*1024));
    printf("  Used:  %llu bytes (%llu MB)\n", used_memory, used_memory / (1024*1024));
    printf("  Free:  %llu bytes (%llu MB)\n", free_memory, free_memory / (1024*1024));
}
