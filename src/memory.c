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

// Bootstrap allocator for early kernel initialization
#define BOOTSTRAP_HEAP_START 0x200000  // 2MB physical
#define BOOTSTRAP_HEAP_SIZE  0x100000  // 1MB for bootstrap
static uint32_t bootstrap_offset = 0;
static bool bootstrap_active = true;  // MUST be true initially!

// Ensure bootstrap is initialized
void bootstrap_init(void) {
    bootstrap_active = true;
    bootstrap_offset = 0;
    printf("Bootstrap allocator initialized at 0x%x\n", BOOTSTRAP_HEAP_START);
}

// Bootstrap allocator - works without paging
void* bootstrap_alloc(uint32_t size) {
    if (!bootstrap_active) {
        printf("Bootstrap allocator called but not active!\n");
        return NULL;
    }
    
    // Align to 16 bytes
    size = (size + 15) & ~15;
    
    if (bootstrap_offset + size > BOOTSTRAP_HEAP_SIZE) {
        printf("Bootstrap allocator out of memory! Requested: %u, Available: %u\n", 
               size, BOOTSTRAP_HEAP_SIZE - bootstrap_offset);
        return NULL;
    }
    
    // Return physical address directly (identity mapped)
    void* addr = (void*)(BOOTSTRAP_HEAP_START + bootstrap_offset);
    bootstrap_offset += size;
    
    printf("Bootstrap alloc: size=%u, addr=0x%x, offset=%u\n", size, (uint32_t)addr, bootstrap_offset);
    
    // Clear the allocated memory
    memset(addr, 0, size);
    
    return addr;
}

// Disable bootstrap allocator after paging is enabled
void bootstrap_disable(void) {
    bootstrap_active = false;
    printf("Bootstrap allocator disabled, used %u KB\n", bootstrap_offset / 1024);
}

// Initializes memory management based on BIOS/bootloader memory map
void memory_init(memory_map_entry_t* mmap, uint32_t mmap_entries) {
    printf("Memory init: Initializing with %u memory map entries\n", mmap_entries);
    
    // Bootstrap allocator is ready to use immediately
    printf("Bootstrap allocator ready at 0x%x, size=%u KB\n", 
           BOOTSTRAP_HEAP_START, BOOTSTRAP_HEAP_SIZE / 1024);
    
    // Initialize bitmap to all allocated (1 means allocated)
    for (uint32_t i = 0; i < MEMORY_BITMAP_SIZE; i++) {
        memory_bitmap[i] = 0xFF;
    }
    
    // Process memory map entries
    for (uint32_t i = 0; i < mmap_entries; i++) {
        printf("Memory region %u: base=0x%llx, len=0x%llx, type=%u\n",
               i, mmap[i].base_addr, mmap[i].length, mmap[i].type);
               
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
                
                // Skip bootstrap heap area
                uint32_t frame_addr = frame * 4096;
                if (frame_addr >= BOOTSTRAP_HEAP_START && 
                    frame_addr < BOOTSTRAP_HEAP_START + BOOTSTRAP_HEAP_SIZE) {
                    continue;
                }
                
                // Mark as free (0)
                memory_bitmap[byte_index] &= ~(1 << bit_index);
                bitmap_entries++;
            }
        }
    }
    mem_ready = true; 
    // Account for bootstrap heap usage
    used_memory = BOOTSTRAP_HEAP_SIZE; // Reserve entire bootstrap area
    free_memory -= BOOTSTRAP_HEAP_SIZE;
    
    printf("Memory initialized: %llu MB total, %llu MB free, %llu MB used\n", 
           total_memory / (1024*1024), free_memory / (1024*1024), used_memory / (1024*1024));
    printf("Bootstrap allocator is active and ready for paging init\n");
}

// Allocate physical frames without mapping (for early init)
void* memory_alloc_physical(uint32_t size) {
    if (size == 0 || size > free_memory) return NULL;
    
    uint32_t frames_needed = (size + PAGE_SIZE - 1) / PAGE_SIZE;
    uint32_t frames_found = 0;
    uint32_t start_frame = 0;
    
    // Find contiguous free frames
    for (uint32_t i = 0; i < bitmap_entries * 8; i++) {
        uint32_t byte_index = i / 8;
        uint8_t bit_index = i % 8;
        
        if (byte_index >= MEMORY_BITMAP_SIZE) break;
        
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
                
                used_memory += frames_needed * PAGE_SIZE;
                free_memory -= frames_needed * PAGE_SIZE;
                
                // Return physical address
                return (void*)(start_frame * PAGE_SIZE);
            }
        } else {
            frames_found = 0;
        }
    }
    
    return NULL;
}

// Main allocator - requires paging to be initialized
void* memory_alloc(uint32_t size) {
    // Cannot allocate before memory is initialized
    if (!mem_ready) {
        printf("ERROR: memory_alloc called before memory initialized!\n");
        return NULL;
    }
    
    // Check if paging is initialized
    if (!kernel_page_directory) {
        printf("ERROR: memory_alloc called before paging initialized!\n");
        return NULL;
    }
    
    /* ---------- 1. Validasi & normalisasi ukuran ---------- */
    if (size == 0 || size > free_memory) return NULL;
    
    uint32_t aligned      = (size + PAGE_SIZE-1) & ~(PAGE_SIZE-1);
    uint32_t total_bytes  = aligned + 2 * PAGE_SIZE;          /* +2 guard  */
    uint32_t frames_needed = total_bytes / PAGE_SIZE;

    if (frames_needed * PAGE_SIZE > free_memory) return NULL;

    /* ---------- 2. Cari blok frame fisik kosong ---------- */
    uint32_t frames_found = 0, start_frame = 0;
    for (uint32_t i = 0; i < bitmap_entries * 8; ++i) {
        if (i / 8 >= MEMORY_BITMAP_SIZE) break;
        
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
    
    // Cannot free bootstrap allocations
    if ((uint32_t)ptr >= BOOTSTRAP_HEAP_START && 
        (uint32_t)ptr < BOOTSTRAP_HEAP_START + BOOTSTRAP_HEAP_SIZE) {
        return;
    }
    
    // Adjust pointer back to include guard page
    void* base_addr = (void*)((char*)ptr - 4096);
    
    // Convert virtual address back to physical frame number
    uint64_t frame;
    if ((uint32_t)base_addr >= KERNEL_HEAP_BASE) {
        frame = ((uint64_t)(uintptr_t)base_addr - KERNEL_HEAP_BASE) / 4096;
    } else {
        frame = ((uint64_t)(uintptr_t)base_addr - KERNEL_VIRTUAL_BASE) / 4096;
    }
    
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
    if (bootstrap_active) {
        printf("  Bootstrap heap: %u bytes used\n", bootstrap_offset);
    }
}