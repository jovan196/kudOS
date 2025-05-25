#include "header/paging.h"
#include "header/memory.h"
#include "header/kprintf.h"
#include <stddef.h>

// External reference to kernel page directory from assembly
extern struct PageDirectory _paging_kernel_page_directory;

// Physical memory management state
struct {
    uint32_t *frame_bitmap;      // Bitmap to track allocated frames
    uint32_t frame_count;        // Total number of 4MB frames
    uint32_t used_frames;        // Number of allocated frames
    uint32_t start_frame;        // First usable frame number
    uint32_t bitmap_size;        // Size of bitmap in 32-bit words
    bool initialized;            // Track if memory manager is ready
} page_manager_state;

// Static bitmap storage for early boot (supports up to 1024 frames = 4GB)
static uint32_t static_frame_bitmap[32];

// Initialize the paging system and memory manager
void paging_init(void) {
    // Calculate the number of 4MB frames available
    // Physical memory from 0x400000 to 0x7FE0000 as mentioned in docs
    uint32_t start_addr = 0x400000;        // 4MB
    uint32_t end_addr = 0x7FE0000;         // ~128MB - some reserved space
    
    page_manager_state.start_frame = start_addr / PAGE_SIZE_4MB;  // Frame 1
    page_manager_state.frame_count = (end_addr - start_addr) / PAGE_SIZE_4MB;
    page_manager_state.used_frames = 0;
    page_manager_state.bitmap_size = (page_manager_state.frame_count + 31) / 32;
    
    // Use static bitmap during early boot
    page_manager_state.frame_bitmap = static_frame_bitmap;
    
    // Clear bitmap (all frames free)
    for (uint32_t i = 0; i < page_manager_state.bitmap_size && i < 32; i++) {
        page_manager_state.frame_bitmap[i] = 0;
    }
    
    page_manager_state.initialized = true;
    
    printf("Memory Manager initialized:\n");
    printf("  - Available frames: %u (4MB each)\n", page_manager_state.frame_count);
    printf("  - Total available memory: %u MB\n", (page_manager_state.frame_count * 4));
    printf("  - Physical memory range: 0x%08x - 0x%08x\n", start_addr, end_addr);
}

// Switch to a different page directory
void paging_use_page_directory(struct PageDirectory *page_dir) {
    uint32_t physical_addr = VIRTUAL_TO_PHYSICAL((uint32_t)page_dir);
    
    __asm__ volatile(
        "mov %0, %%cr3"
        :
        : "r"(physical_addr)
        : "memory"
    );
}

// =============================================================================
// FRAME ALLOCATOR IMPLEMENTATION
// =============================================================================

// Find a free physical frame using First-Fit strategy
static uint32_t find_free_frame(void) {
    if (!page_manager_state.initialized) {
        printf("Error: Memory manager not initialized!\n");
        return 0;
    }

    // First-fit allocation strategy
    for (uint32_t word = 0; word < page_manager_state.bitmap_size; word++) {
        if (page_manager_state.frame_bitmap[word] != 0xFFFFFFFF) {
            // Found a word with free bits
            for (uint32_t bit = 0; bit < 32; bit++) {
                uint32_t frame_idx = word * 32 + bit;
                if (frame_idx >= page_manager_state.frame_count) break;
                
                if (!(page_manager_state.frame_bitmap[word] & (1 << bit))) {
                    // Mark frame as used
                    page_manager_state.frame_bitmap[word] |= (1 << bit);
                    page_manager_state.used_frames++;
                    
                    uint32_t frame_number = page_manager_state.start_frame + frame_idx;
                    printf("Frame allocated: #%u (physical: 0x%08x)\n", 
                           frame_number, frame_number * PAGE_SIZE_4MB);
                    return frame_number;
                }
            }
        }
    }
    
    printf("Error: No free frames available!\n");
    return 0; // No free frame found
}

// Alternative allocation strategies for advanced use
static uint32_t find_free_frame_best_fit(uint32_t requested_frames) {
    // Best-fit: Find the smallest block that can satisfy the request
    // For now, just use first-fit since we're dealing with single frames
    return find_free_frame();
}

// Allocate multiple contiguous frames (for large allocations)
static uint32_t allocate_contiguous_frames(uint32_t frame_count) {
    if (!page_manager_state.initialized || frame_count == 0) {
        return 0;
    }
    
    // Search for contiguous free frames
    for (uint32_t start_idx = 0; start_idx <= page_manager_state.frame_count - frame_count; start_idx++) {
        bool found_block = true;
        
        // Check if we have frame_count contiguous free frames starting at start_idx
        for (uint32_t i = 0; i < frame_count; i++) {
            uint32_t frame_idx = start_idx + i;
            uint32_t word = frame_idx / 32;
            uint32_t bit = frame_idx % 32;
            
            if (word >= page_manager_state.bitmap_size || 
                (page_manager_state.frame_bitmap[word] & (1 << bit))) {
                found_block = false;
                break;
            }
        }
        
        if (found_block) {
            // Allocate all frames in the block
            for (uint32_t i = 0; i < frame_count; i++) {
                uint32_t frame_idx = start_idx + i;
                uint32_t word = frame_idx / 32;
                uint32_t bit = frame_idx % 32;
                page_manager_state.frame_bitmap[word] |= (1 << bit);
            }
            
            page_manager_state.used_frames += frame_count;
            uint32_t first_frame = page_manager_state.start_frame + start_idx;
            
            printf("Contiguous frames allocated: %u frames starting at #%u\n", 
                   frame_count, first_frame);
            return first_frame;
        }
    }
    
    printf("Error: Cannot find %u contiguous free frames!\n", frame_count);
    return 0;
}

// =============================================================================
// FRAME DEALLOCATOR IMPLEMENTATION  
// =============================================================================

// Free a physical frame
static void free_frame(uint32_t frame_number) {
    if (!page_manager_state.initialized) {
        printf("Error: Memory manager not initialized!\n");
        return;
    }
    
    if (frame_number < page_manager_state.start_frame) {
        printf("Error: Cannot free frame #%u (below start frame)\n", frame_number);
        return;
    }
    
    uint32_t frame_idx = frame_number - page_manager_state.start_frame;
    if (frame_idx >= page_manager_state.frame_count) {
        printf("Error: Cannot free frame #%u (above end frame)\n", frame_number);
        return;
    }
    
    uint32_t word = frame_idx / 32;
    uint32_t bit = frame_idx % 32;
    
    if (page_manager_state.frame_bitmap[word] & (1 << bit)) {
        page_manager_state.frame_bitmap[word] &= ~(1 << bit);
        page_manager_state.used_frames--;
        printf("Frame freed: #%u (physical: 0x%08x)\n", 
               frame_number, frame_number * PAGE_SIZE_4MB);
    } else {
        printf("Warning: Attempted to free already free frame #%u\n", frame_number);
    }
}

// Free multiple contiguous frames
static void free_contiguous_frames(uint32_t start_frame, uint32_t frame_count) {
    printf("Freeing %u contiguous frames starting at #%u\n", frame_count, start_frame);
    
    for (uint32_t i = 0; i < frame_count; i++) {
        free_frame(start_frame + i);
    }
}

// =============================================================================
// FREE MEMORY CHECK IMPLEMENTATION
// =============================================================================

// Check if allocation is possible
bool paging_allocate_check(uint32_t frame_count) {
    if (!page_manager_state.initialized) {
        return false;
    }
    
    uint32_t available_frames = page_manager_state.frame_count - page_manager_state.used_frames;
    return available_frames >= frame_count;
}

// Get detailed memory statistics
void paging_get_memory_stats(uint32_t *total_frames, uint32_t *used_frames, 
                            uint32_t *free_frames, uint32_t *total_mb) {
    if (!page_manager_state.initialized) {
        *total_frames = *used_frames = *free_frames = *total_mb = 0;
        return;
    }
    
    *total_frames = page_manager_state.frame_count;
    *used_frames = page_manager_state.used_frames;
    *free_frames = page_manager_state.frame_count - page_manager_state.used_frames;
    *total_mb = page_manager_state.frame_count * 4; // 4MB per frame
}

// Print memory usage statistics
void paging_print_memory_stats(void) {
    if (!page_manager_state.initialized) {
        printf("Memory manager not initialized\n");
        return;
    }
    
    uint32_t free_frames = page_manager_state.frame_count - page_manager_state.used_frames;
    uint32_t usage_percent = (page_manager_state.used_frames * 100) / page_manager_state.frame_count;
    
    printf("Memory Statistics:\n");
    printf("  Total frames: %u (4MB each)\n", page_manager_state.frame_count);
    printf("  Used frames:  %u (%u MB)\n", page_manager_state.used_frames, page_manager_state.used_frames * 4);
    printf("  Free frames:  %u (%u MB)\n", free_frames, free_frames * 4);
    printf("  Usage:        %u%%\n", usage_percent);
}

// Check for memory fragmentation
uint32_t paging_get_largest_free_block(void) {
    if (!page_manager_state.initialized) {
        return 0;
    }
    
    uint32_t largest_block = 0;
    uint32_t current_block = 0;
    
    for (uint32_t frame_idx = 0; frame_idx < page_manager_state.frame_count; frame_idx++) {
        uint32_t word = frame_idx / 32;
        uint32_t bit = frame_idx % 32;
        
        if (!(page_manager_state.frame_bitmap[word] & (1 << bit))) {
            // Free frame
            current_block++;
            if (current_block > largest_block) {
                largest_block = current_block;
            }
        } else {
            // Used frame
            current_block = 0;
        }
    }
    
    return largest_block;
}

// =============================================================================
// USER PAGE FRAME ALLOCATION INTERFACE
// =============================================================================

// Allocate a user page frame
int8_t paging_allocate_user_page_frame(struct PageDirectory *page_dir, void *virtual_addr) {
    uint32_t vaddr = (uint32_t)virtual_addr;
    
    // Ensure virtual address is 4MB aligned
    if (vaddr & (PAGE_SIZE_4MB - 1)) {
        printf("Error: Virtual address 0x%08x not 4MB aligned\n", vaddr);
        return -1;
    }
    
    // Ensure it's in user space (below kernel virtual base)
    if (vaddr >= KERNEL_VIRTUAL_BASE) {
        printf("Error: Virtual address 0x%08x in kernel space\n", vaddr);
        return -1;
    }
    
    uint32_t pd_index = VIRTUAL_TO_PD_INDEX(vaddr);
    
    // Check if page is already allocated
    if (page_dir->table[pd_index].flag.present) {
        printf("Error: Virtual address 0x%08x already mapped\n", vaddr);
        return -1;
    }
    
    // Find free physical frame
    uint32_t frame = find_free_frame();
    if (frame == 0) {
        printf("Error: No free frames for virtual address 0x%08x\n", vaddr);
        return -1;
    }
    
    // Setup page directory entry
    page_dir->table[pd_index].raw = 0;
    page_dir->table[pd_index].flag.present = 1;
    page_dir->table[pd_index].flag.read_write = 1;
    page_dir->table[pd_index].flag.user_supervisor = 1; // User accessible
    page_dir->table[pd_index].flag.page_size = 1;       // 4MB page
    
    // Set frame address - for 4MB pages, use bits 31-22
    uint32_t frame_addr = frame * PAGE_SIZE_4MB;
    page_dir->table[pd_index].raw &= 0x003FFFFF;  // Clear bits 31-22
    page_dir->table[pd_index].raw |= (frame_addr & 0xFFC00000);  // Set frame address bits
    
    // Invalidate TLB entry for this virtual address
    __asm__ volatile(
        "invlpg %0"
        :
        : "m"(*(uint8_t*)vaddr)
        : "memory"
    );
    
    printf("Mapped virtual 0x%08x to physical frame #%u\n", vaddr, frame);
    return 0;
}

// Free a user page frame
int8_t paging_free_user_page_frame(struct PageDirectory *page_dir, void *virtual_addr) {
    uint32_t vaddr = (uint32_t)virtual_addr;
    
    // Ensure virtual address is 4MB aligned
    if (vaddr & (PAGE_SIZE_4MB - 1)) {
        printf("Error: Virtual address 0x%08x not 4MB aligned\n", vaddr);
        return -1;
    }
    
    uint32_t pd_index = VIRTUAL_TO_PD_INDEX(vaddr);
    
    // Check if page is allocated
    if (!page_dir->table[pd_index].flag.present) {
        printf("Error: Virtual address 0x%08x not mapped\n", vaddr);
        return -1;
    }
    
    // Get physical frame number
    uint32_t frame_addr = page_dir->table[pd_index].raw & 0xFFC00000;
    uint32_t frame = frame_addr / PAGE_SIZE_4MB;
    
    // Free the physical frame
    free_frame(frame);
    
    // Clear page directory entry
    page_dir->table[pd_index].raw = 0;
    
    // Invalidate TLB entry
    __asm__ volatile(
        "invlpg %0"
        :
        : "m"(*(uint8_t*)vaddr)
        : "memory"
    );
    
    printf("Unmapped virtual 0x%08x from physical frame #%u\n", vaddr, frame);
    return 0;
}