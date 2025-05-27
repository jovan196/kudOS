#include "header/paging.h"
#include "header/memory.h"
#include "header/kprintf.h"
#include "header/interrupt.h"
#include "header/stdlib/string.h"
#include "header/cpu/idt.h"
#include "header/process.h"

// Kernel virtual base address (higher half kernel at 3GB)
#define KERNEL_VIRTUAL_BASE 0xC0000000
#define KERNEL_HEAP_START   0xD0000000

// CRITICAL: Statically allocate kernel page directory and initial page tables
// This avoids chicken-and-egg problem with memory allocation
__attribute__((aligned(4096))) static page_directory_t kernel_pd;
__attribute__((aligned(4096))) static page_table_t kernel_page_tables[8]; // 8 page tables for initial mapping

page_directory_t* kernel_page_directory = NULL;
page_directory_t* current_page_directory = NULL;

// Enable paging by setting CR0.PG bit
void paging_enable(void) {
    uint32_t cr0;
    __asm__ volatile("mov %%cr0, %0" : "=r"(cr0));
    cr0 |= 0x80000000; // Set PG bit
    __asm__ volatile("mov %0, %%cr0" : : "r"(cr0));
}

// Switch page directory by loading CR3
void paging_switch_directory(page_directory_t* dir) {
    current_page_directory = dir;
    __asm__ volatile("mov %0, %%cr3" : : "r"((uint32_t)dir));
}

// Flush single TLB entry
void paging_flush_tlb_entry(uint32_t virtual_addr) {
    __asm__ volatile("invlpg (%0)" : : "r"(virtual_addr) : "memory");
}

// Simple page mapping for early init (before dynamic allocation works)
static void early_map_page(uint32_t virtual_addr, uint32_t physical_addr, uint32_t flags) {
    virtual_address_t vaddr = { .value = virtual_addr };
    
    // Use pre-allocated page tables for early mappings
    static int next_table = 0;
    
    uint32_t pd_index = vaddr.directory;
    uint32_t pt_index = vaddr.table;
    
    // Check if we need a new page table
    if (!(kernel_pd.entries[pd_index] & PAGE_PRESENT)) {
        if (next_table >= 8) {
            printf("ERROR: Out of pre-allocated page tables!\n");
            return;
        }
        
        // Use next pre-allocated page table
        page_table_t* table = &kernel_page_tables[next_table++];
        memset(table, 0, sizeof(page_table_t));
        
        // Set page directory entry (use physical address of table)
        uint32_t table_phys = (uint32_t)table;
        kernel_pd.entries[pd_index] = (table_phys & PAGE_ALIGN_MASK) | PAGE_PRESENT | PAGE_WRITABLE;
    }
    
    // Get page table
    uint32_t table_phys = kernel_pd.entries[pd_index] & PAGE_ALIGN_MASK;
    page_table_t* table = (page_table_t*)table_phys;
    
    // Set page table entry
    table->entries[pt_index] = (physical_addr & PAGE_ALIGN_MASK) | flags | PAGE_PRESENT;
}

// Initialize paging for kernel
void paging_init(void) {
    printf("Initializing paging subsystem...\n");
    
    // Use statically allocated page directory
    kernel_page_directory = &kernel_pd;
    memset(kernel_page_directory, 0, sizeof(page_directory_t));
    
    printf("Kernel page directory at 0x%x (static allocation)\n", (uint32_t)kernel_page_directory);
    
    // Identity map first 8MB for kernel init (0x000000 - 0x800000)
    printf("Identity mapping first 8MB...\n");
    for (uint32_t addr = 0; addr < 8 * 1024 * 1024; addr += PAGE_SIZE) {
        early_map_page(addr, addr, PAGE_PRESENT | PAGE_WRITABLE);
    }
    
    // Map kernel to higher half (0xC0000000+)
    printf("Mapping kernel to higher half...\n");
    for (uint32_t i = 0; i < 8 * 1024 * 1024; i += PAGE_SIZE) {
        early_map_page(KERNEL_VIRTUAL_BASE + i, i, PAGE_PRESENT | PAGE_WRITABLE);
    }
    
    // Map VGA buffer
    early_map_page(0xB8000, 0xB8000, PAGE_PRESENT | PAGE_WRITABLE);
    early_map_page(KERNEL_VIRTUAL_BASE + 0xB8000, 0xB8000, PAGE_PRESENT | PAGE_WRITABLE);
    
    // Set up page fault handler
    set_interrupt_gate(14, page_fault_handler_asm, 0);
    
    // Load page directory
    paging_switch_directory(kernel_page_directory);
    
    // Enable paging
    paging_enable();
    
    printf("Paging enabled with higher-half kernel mapping\n");
}

// Create a new page directory (for processes) - simplified version
page_directory_t* paging_create_directory(void) {
    // After paging is enabled, we can use normal allocation
    page_directory_t* dir = (page_directory_t*)memory_alloc(sizeof(page_directory_t));
    if (!dir) return NULL;
    
    memset(dir, 0, sizeof(page_directory_t));
    
    // Copy kernel mappings (upper 1GB)
    for (int i = 768; i < 1024; i++) {
        dir->entries[i] = kernel_page_directory->entries[i];
    }
    
    return dir;
}

// Map a virtual page to physical page (after paging is enabled)
void paging_map_page(page_directory_t* dir, uint32_t virtual_addr, 
                     uint32_t physical_addr, uint32_t flags) {
    virtual_address_t vaddr = { .value = virtual_addr };
    
    uint32_t pd_entry = dir->entries[vaddr.directory];
    page_table_t* table;
    
    if (!(pd_entry & PAGE_PRESENT)) {
        // Need to allocate a new page table
        table = (page_table_t*)memory_alloc(sizeof(page_table_t));
        if (!table) {
            printf("Failed to allocate page table\n");
            return;
        }
        memset(table, 0, sizeof(page_table_t));
        
        // For kernel page tables, convert to physical
        uint32_t table_phys;
        if ((uint32_t)table >= KERNEL_VIRTUAL_BASE) {
            table_phys = (uint32_t)table - KERNEL_VIRTUAL_BASE;
        } else {
            table_phys = (uint32_t)table;
        }
        
        uint32_t pd_flags = PAGE_PRESENT | PAGE_WRITABLE;
        if (flags & PAGE_USER) {
            pd_flags |= PAGE_USER;
        }
        dir->entries[vaddr.directory] = (table_phys & PAGE_ALIGN_MASK) | pd_flags;
    } else {
        // Get existing page table
        uint32_t table_phys = pd_entry & PAGE_ALIGN_MASK;
        if (table_phys < KERNEL_VIRTUAL_BASE) {
            table = (page_table_t*)(table_phys + KERNEL_VIRTUAL_BASE);
        } else {
            table = (page_table_t*)table_phys;
        }
    }
    
    table->entries[vaddr.table] = (physical_addr & PAGE_ALIGN_MASK) | flags | PAGE_PRESENT;
    paging_flush_tlb_entry(virtual_addr);
}

// Unmap a virtual page
void paging_unmap_page(page_directory_t* dir, uint32_t virtual_addr) {
    virtual_address_t vaddr = { .value = virtual_addr };
    uint32_t pd_entry = dir->entries[vaddr.directory];
    if (!(pd_entry & PAGE_PRESENT)) return;
    
    uint32_t table_phys = pd_entry & PAGE_ALIGN_MASK;
    page_table_t* table;
    if (table_phys < KERNEL_VIRTUAL_BASE) {
        table = (page_table_t*)(table_phys + KERNEL_VIRTUAL_BASE);
    } else {
        table = (page_table_t*)table_phys;
    }
    
    table->entries[vaddr.table] = 0;
    paging_flush_tlb_entry(virtual_addr);
}

// Allocate and map user pages for a process
int paging_map_user_pages(page_directory_t* dir, uint32_t virtual_start, 
                         uint32_t size, uint32_t flags) {
    printf("Mapping user pages: vaddr=0x%x, size=0x%x\n", virtual_start, size);
    
    uint32_t pages_needed = (size + PAGE_SIZE - 1) / PAGE_SIZE;
    
    for (uint32_t i = 0; i < pages_needed; i++) {
        uint32_t virtual_addr = virtual_start + (i * PAGE_SIZE);
        
        // Allocate physical page
        void* phys_page = memory_alloc(PAGE_SIZE);
        if (!phys_page) {
            printf("Failed to allocate physical page\n");
            return -1;
        }
        
        uint32_t physical_addr = (uint32_t)phys_page - KERNEL_VIRTUAL_BASE;
        memset(phys_page, 0, PAGE_SIZE);
        
        paging_map_page(dir, virtual_addr, physical_addr, flags);
    }
    
    return 0;
}

// Get physical address from virtual
uint32_t paging_get_physical_addr(page_directory_t* dir, uint32_t virtual_addr) {
    virtual_address_t vaddr = { .value = virtual_addr };
    
    uint32_t pd_entry = dir->entries[vaddr.directory];
    if (!(pd_entry & PAGE_PRESENT)) {
        return 0;
    }
    
    uint32_t table_phys = pd_entry & PAGE_ALIGN_MASK;
    page_table_t* table;
    if (table_phys < KERNEL_VIRTUAL_BASE) {
        table = (page_table_t*)(table_phys + KERNEL_VIRTUAL_BASE);
    } else {
        table = (page_table_t*)table_phys;
    }
    
    uint32_t pt_entry = table->entries[vaddr.table];
    if (!(pt_entry & PAGE_PRESENT)) {
        return 0;
    }
    
    return (pt_entry & PAGE_ALIGN_MASK) + (virtual_addr & 0xFFF);
}

// Check if virtual address is mapped
bool paging_is_mapped(page_directory_t* dir, uint32_t virtual_addr) {
    return paging_get_physical_addr(dir, virtual_addr) != 0;
}

// Page fault handler
void page_fault_handler(struct InterruptFrame* frame) {
    uint32_t faulting_address;
    __asm__ volatile("mov %%cr2, %0" : "=r"(faulting_address));
    
    int present = frame->error_code & 0x1;
    int write = frame->error_code & 0x2;
    int user = frame->error_code & 0x4;
    
    printf("\n!!! PAGE FAULT !!!\n");
    printf("Faulting address: 0x%x\n", faulting_address);
    printf("Error: [%s] %s %s\n",
           present ? "present" : "not present",
           write ? "write" : "read",
           user ? "user-mode" : "kernel-mode");
    printf("EIP: 0x%x\n", frame->eip);
    
    printf("System halted.\n");
    while(1) {
        __asm__ volatile("hlt");
    }
}