#include "header/memory.h"
#include "header/kprintf.h"
#include "header/stdlib/string.h"
#include "header/paging.h"
#include <stddef.h>  
#include <stdint.h> 

// Kernel virtual address base (3GB mark)
#define KERNEL_VIRTUAL_BASE 0xC0000000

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
/**
void* memory_alloc(uint32_t size) {
    if (size == 0 || size > free_memory) return NULL;
    
    // Add guard pages and align size
    uint32_t aligned_size = ((size + PAGE_SIZE-1) / PAGE_SIZE) * ~(PAGE_SIZE - 1);
    uint32_t total_size = aligned_size + 2 * PAGE_SIZE; // Guard page before and after
    
    // Calculate number of frames needed including guard pages
    uint32_t frames_needed = total_size / PAGE_SIZE;

    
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
                
                // Map to kernel virtual address space
                void* base_addr = (void*)(KERNEL_VIRTUAL_BASE + (start_frame * 4096));
                
                // Clear all pages first
                for (uint32_t j = 0; j < frames_needed; j++) {
                    void* page_addr = (void*)((char*)base_addr + (j * 4096));
                    memset(page_addr, 0, 4096);
                }
                
                // Set guard pages with special pattern
                memset(base_addr, 0xDE, 4096); // First guard page
                memset((void*)((char*)base_addr + total_size - 4096), 0xDE, 4096); // Last guard page
                
                // Return address after first guard page
                void* user_addr = (void*)((char*)base_addr + 4096);
                
                printf("Memory allocated: base=0x%x user=0x%x guard_end=0x%x size=%u\n",
                       (unsigned int)base_addr,
                       (unsigned int)user_addr,
                       (unsigned int)((char*)base_addr + total_size),
                       aligned_size);
                
                return user_addr;
            }
        } else {
            frames_found = 0;
        }
    }
    
    return NULL; // No memory available
}
*/

void* memory_alloc(uint32_t size) {
    /* ---------- 1. Validasi & normalisasi ukuran ---------- */
    if (size == 0 || size > free_memory) return NULL;

    uint32_t aligned      = (size + PAGE_SIZE-1) & ~(PAGE_SIZE-1);
    uint32_t total_bytes  = aligned + 2 * PAGE_SIZE;          /* +2 guard  */
    uint32_t frames_needed = total_bytes / PAGE_SIZE;

    if (frames_needed * PAGE_SIZE > free_memory) return NULL;

    /* ---------- 2. Cari blok frame fisik kosong ---------- */
    uint32_t frames_found = 0, start_frame = 0;
    for (uint32_t i = 0; i < bitmap_entries; ++i) {
        if (!(memory_bitmap[i >> 3] & (1 << (i & 7)))) {
            if (frames_found == 0) start_frame = i;
            if (++frames_found == frames_needed) break;
        } else {
            frames_found = 0;
        }
    }
    if (frames_found != frames_needed) return NULL;       /* OOM */

    /* ---------- 3. Tandai bitmap terpakai ---------- */
    for (uint32_t j = 0; j < frames_needed; ++j) {
        uint32_t f = start_frame + j;
        memory_bitmap[f >> 3] |= (1 << (f & 7));
    }
    used_memory += frames_needed * PAGE_SIZE;
    free_memory -= frames_needed * PAGE_SIZE;

    /* ---------- 4. Buat mapping ke ruang virtual kernel ---------- */
    uintptr_t virt_base = KERNEL_HEAP_BASE + (start_frame * PAGE_SIZE);

    for (uint32_t j = 0; j < frames_needed; ++j) {
        uint32_t phys = (start_frame + j) * PAGE_SIZE;
        uintptr_t virt = virt_base + j * PAGE_SIZE;

        paging_map_page(kernel_page_directory,
                        virt, phys,
                        PAGE_PRESENT | PAGE_WRITABLE);      /* supervisor RW */
    }

    /* ---------- 5. Guard-page: unmap head & tail ---------- */
    paging_unmap_page(kernel_page_directory, virt_base);                               /* head  */
    paging_unmap_page(kernel_page_directory, virt_base + (frames_needed-1)*PAGE_SIZE); /* tail  */

    /* ---------- 6. Clear halaman usable ---------- */
    for (uint32_t j = 1; j < frames_needed-1; ++j) {   /* skip guard  */
        memset((void*)(virt_base + j*PAGE_SIZE), 0, PAGE_SIZE);
    }

    /* ---------- 7. Return pointer ke area usable ---------- */
    return (void*)(virt_base + PAGE_SIZE);   /* lewati guard pertama */
}


void memory_free(void* ptr) {
    if (!ptr) return;
    
    // Adjust pointer back to include guard page
    void* base_addr = (void*)((char*)ptr - 4096);
    
    // Check guard pages
    unsigned char* guard1 = (unsigned char*)base_addr;
    unsigned char* guard2 = (unsigned char*)((char*)ptr + 4096); // Assuming minimum 3-page allocation
    
    bool guard1_valid = true;
    bool guard2_valid = true;
    
    for (int i = 0; i < 4096; i++) {
        if (guard1[i] != 0xDE) guard1_valid = false;
        if (guard2[i] != 0xDE) guard2_valid = false;
    }
    
    if (!guard1_valid || !guard2_valid) {
        printf("WARNING: Guard page corruption detected at 0x%x\n", (unsigned int)ptr);
        printf("  First guard page: %s\n", guard1_valid ? "intact" : "corrupted");
        printf("  Last guard page:  %s\n", guard2_valid ? "intact" : "corrupted");
    }
    
    // Convert virtual address back to physical frame number
    uint64_t frame = ((uint64_t)(uintptr_t)base_addr - KERNEL_VIRTUAL_BASE) / 4096;
    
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
