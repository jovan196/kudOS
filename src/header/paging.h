#ifndef PAGING_H
#define PAGING_H

#include <stdint.h>
#include <stdbool.h>

// Forward declaration
struct InterruptFrame;

// Page size and alignment
#define PAGE_SIZE       4096
#define PAGE_ALIGN_MASK 0xFFFFF000

// Page flags
#define PAGE_PRESENT    0x001
#define PAGE_WRITABLE   0x002
#define PAGE_USER       0x004
#define PAGE_ACCESSED   0x020
#define PAGE_DIRTY      0x040

// Virtual address structure
typedef union {
    struct {
        uint32_t offset    : 12;
        uint32_t table     : 10;
        uint32_t directory : 10;
    };
    uint32_t value;
} virtual_address_t;

// Page table entry
typedef uint32_t page_table_entry_t;

// Page table structure (1024 entries)
typedef struct {
    page_table_entry_t entries[1024];
} __attribute__((aligned(4096))) page_table_t;

// Page directory entry
typedef uint32_t page_directory_entry_t;

// Page directory structure (1024 entries)
typedef struct {
    page_directory_entry_t entries[1024];
} __attribute__((aligned(4096))) page_directory_t;

// Kernel heap base address
#define KERNEL_HEAP_BASE 0xD0000000

// User space memory layout
#define USER_VIRTUAL_BASE 0x08048000  // Standard user space start
#define USER_HEAP_BASE    0x08050000  // User heap start
#define USER_STACK_BASE   0xBFFF0000  // User stack base
#define USER_STACK_SIZE   0x2000       // 8KB user stack

// Global page directories
extern page_directory_t* kernel_page_directory;
extern page_directory_t* current_page_directory;

// Page fault handler
extern void page_fault_handler_asm(void);
void page_fault_handler(struct InterruptFrame* frame);

// Paging functions
void paging_init(void);
void paging_enable(void);
void paging_switch_directory(page_directory_t* dir);
void paging_flush_tlb_entry(uint32_t virtual_addr);

// Page directory management
page_directory_t* paging_create_directory(void);

// Page mapping functions
void paging_map_page(page_directory_t* dir, uint32_t virtual_addr, 
                     uint32_t physical_addr, uint32_t flags);
void paging_unmap_page(page_directory_t* dir, uint32_t virtual_addr);

// User page allocation
int paging_map_user_pages(page_directory_t* dir, uint32_t virtual_start, 
                         uint32_t size, uint32_t flags);

// Address translation
uint32_t paging_get_physical_addr(page_directory_t* dir, uint32_t virtual_addr);
bool paging_is_mapped(page_directory_t* dir, uint32_t virtual_addr);

#endif // PAGING_H