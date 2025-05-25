#ifndef _PAGING_H
#define _PAGING_H

#include <stdint.h>
#include <stdbool.h>

// Page Directory Entry Flags
struct PageDirectoryEntryFlag {
    uint8_t present        : 1;  // Present bit
    uint8_t read_write     : 1;  // Read/Write bit (0=read-only, 1=read/write)
    uint8_t user_supervisor: 1;  // User/Supervisor bit (0=supervisor, 1=user)
    uint8_t write_through  : 1;  // Page-level write-through
    uint8_t cache_disable  : 1;  // Page-level cache disable
    uint8_t accessed       : 1;  // Accessed bit (set by processor)
    uint8_t dirty          : 1;  // Dirty bit (set by processor when page is written)
    uint8_t page_size      : 1;  // Page size (must be 1 for 4MB pages)
    uint8_t global         : 1;  // Global page (ignored in our implementation)
    uint8_t available_1    : 1;  // Available for OS use
    uint8_t available_2    : 1;  // Available for OS use  
    uint8_t available_3    : 1;  // Available for OS use
    uint8_t page_attr_table: 1;  // Page Attribute Table (bit 12)
    uint32_t frame_address : 19; // High 19 bits of 4MB page frame address (bits 31-13)
} __attribute__((packed));

// Page Directory Entry for 4MB pages
struct PageDirectoryEntry {
    union {
        uint32_t raw;
        struct PageDirectoryEntryFlag flag;
    };
} __attribute__((packed));

// Page Directory - contains 1024 entries for 4GB address space
struct PageDirectory {
    struct PageDirectoryEntry table[1024];
} __attribute__((packed));

// Helper macros for page calculations
#define PAGE_SIZE_4MB           0x400000    // 4 MiB
#define PAGE_DIRECTORY_ENTRIES  1024
#define VIRTUAL_TO_PD_INDEX(vaddr) (((uint32_t)(vaddr)) >> 22)

// Kernel virtual address base
#define KERNEL_VIRTUAL_BASE     0xC0000000

// External reference to kernel page directory (defined in kernel-entrypoint.s)
extern struct PageDirectory _paging_kernel_page_directory;

// Helper macros for address conversion
#define VIRTUAL_TO_PHYSICAL(vaddr) ((uint32_t)(vaddr) - KERNEL_VIRTUAL_BASE)
#define PHYSICAL_TO_VIRTUAL(paddr) ((uint32_t)(paddr) + KERNEL_VIRTUAL_BASE)

// Core paging functions
void paging_init(void);
void paging_use_page_directory(struct PageDirectory *page_dir);

// Frame allocation/deallocation interface
int8_t paging_allocate_user_page_frame(struct PageDirectory *page_dir, void *virtual_addr);
int8_t paging_free_user_page_frame(struct PageDirectory *page_dir, void *virtual_addr);

// Memory availability checking
bool paging_allocate_check(uint32_t frame_count);
void paging_get_memory_stats(uint32_t *total_frames, uint32_t *used_frames, 
                            uint32_t *free_frames, uint32_t *total_mb);
void paging_print_memory_stats(void);
uint32_t paging_get_largest_free_block(void);

#endif