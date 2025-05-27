#ifndef _PAGING_H
#define _PAGING_H

#include <stdint.h>
#include <stdbool.h>

// Page size constants
#define PAGE_SIZE           4096
#define PAGE_ENTRIES        1024
#define PAGE_ALIGN_MASK     0xFFFFF000
#define KERNEL_HEAP_BASE    0xC1000000

// User space memory layout constants
#define USER_VIRTUAL_BASE   0x08048000  // Standard user program base
#define USER_STACK_BASE     0xBFFFE000  // User stack base (just below 3GB)
#define USER_STACK_SIZE     0x2000      // 8KB user stack
#define USER_HEAP_BASE      0x10000000  // User heap base

// Page directory/table entry flags
#define PAGE_PRESENT        0x001   // Page present in memory
#define PAGE_WRITABLE       0x002   // Page is writable
#define PAGE_USER           0x004   // Page accessible from user mode
#define PAGE_WRITE_THROUGH  0x008   // Write-through caching
#define PAGE_CACHE_DISABLE  0x010   // Disable caching
#define PAGE_ACCESSED       0x020   // Page has been accessed
#define PAGE_DIRTY          0x040   // Page has been written to
#define PAGE_SIZE_4MB       0x080   // 4MB page (for PSE)
#define PAGE_GLOBAL         0x100   // Global page (not flushed on CR3 reload)

// Virtual address breakdown (32-bit)
// 31-22: Page Directory Index (10 bits)
// 21-12: Page Table Index (10 bits)  
// 11-0:  Page Offset (12 bits)

typedef struct {
    uint32_t entries[PAGE_ENTRIES];
} __attribute__((packed)) page_directory_t;

typedef struct {
    uint32_t entries[PAGE_ENTRIES];
} __attribute__((packed)) page_table_t;

// Virtual address structure for easy manipulation
typedef union {
    struct {
        uint32_t offset : 12;
        uint32_t table : 10;
        uint32_t directory : 10;
    } __attribute__((packed));
    uint32_t value;
} virtual_address_t;

// Global kernel page directory
extern page_directory_t* kernel_page_directory;
extern page_directory_t* current_page_directory;

// Basic paging functions
void paging_init(void);
void paging_enable(void);
void paging_switch_directory(page_directory_t* dir);
page_directory_t* paging_create_directory(void);
void paging_map_page(page_directory_t* dir, uint32_t virtual_addr, 
                     uint32_t physical_addr, uint32_t flags);
void paging_unmap_page(page_directory_t* dir, uint32_t virtual_addr);
uint32_t paging_get_physical_address(page_directory_t* dir, uint32_t virtual_addr);
void paging_flush_tlb_entry(uint32_t virtual_addr);

// Enhanced paging functions for user space
int paging_map_user_pages(page_directory_t* dir, uint32_t virtual_start, 
                         uint32_t size, uint32_t flags);
uint32_t paging_get_physical_addr(page_directory_t* dir, uint32_t virtual_addr);
bool paging_is_mapped(page_directory_t* dir, uint32_t virtual_addr);

// Page fault handler
struct InterruptFrame;
void page_fault_handler(struct InterruptFrame *frame);
void page_fault_handler_asm(void);

#endif