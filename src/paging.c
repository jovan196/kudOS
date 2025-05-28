#include "header/paging.h"
#include "header/memory.h"
#include "header/physmem.h"
#include "header/kprintf.h"
#include "header/interrupt.h"
#include "header/stdlib/string.h"
#include "header/cpu/idt.h"

// Kernel virtual base address (higher half kernel at 3GB)
#define KERNEL_VIRTUAL_BASE 0xC0000000
#define KERNEL_HEAP_START   0xD0000000

page_directory_t* kernel_page_directory = NULL;
page_directory_t* current_page_directory = NULL;

uint32_t default_pd_phys;

// Enable paging by setting CR0.PG bit
void paging_enable(void) {
    uint32_t cr0;
    __asm__ volatile("mov %%cr0, %0" : "=r"(cr0));
    cr0 |= 0x80000000; // Set PG bit
    __asm__ volatile("mov %0, %%cr0" : : "r"(cr0));
}

// Switch page directory by loading CR3
// void paging_switch_directory(page_directory_t* dir) {
//     current_page_directory = dir;
//     __asm__ volatile("mov %0, %%cr3" : : "r"((uint32_t)dir));
// }

// Switch page directory: CR3 ← physical_base. Virtual pointer tidak diubah di sini.
void paging_switch_physical(uint32_t phys_base) {
    current_page_directory = (page_directory_t*)((uint32_t)phys_base);
    __asm__ volatile("mov %0, %%cr3" : : "r"(phys_base));
}

// Flush single TLB entry
void paging_flush_tlb_entry(uint32_t virtual_addr) {
    __asm__ volatile("invlpg (%0)" : : "r"(virtual_addr) : "memory");
}

// Create a new page directory (for processes)
page_directory_t* paging_create_directory(uint32_t *out_phys_base) {
    if (!out_phys_base) return NULL;
    // 1) Alokasi frame fisik untuk PD
    int32_t frame = (int32_t)frame_alloc();
    if (frame < 0) return NULL;
    uint32_t phys = (uint32_t)frame << 12;
    *out_phys_base = phys;

    // 2) Virtual mapping: frame tersebut sudah identity‐mapped di kernel init
    page_directory_t* dir = (page_directory_t*)phys;
    memset(dir, 0, sizeof(page_directory_t));
    
    // Copy kernel mappings (upper 1GB) from kernel directory
    // This ensures kernel is always mapped in every process
    for (int i = 768; i < 1024; i++) { // Entries 768-1023 map 3GB-4GB
        dir->entries[i] = kernel_page_directory->entries[i];
    }
    printf("New PD at phys=0x%x, virt=0x%x\n", phys, (uint32_t)dir);
    
    return dir;
}

// Map a virtual page to physical page
void paging_map_page(page_directory_t* dir, uint32_t virtual_addr, 
                     uint32_t physical_addr, uint32_t flags) {
    virtual_address_t vaddr = { .value = virtual_addr };
    
    // Get page directory entry
    uint32_t pd_entry = dir->entries[vaddr.directory];
    page_table_t* table;
    
    // Check if page table exists
    if (!(pd_entry & PAGE_PRESENT)) {
        /* Buat page-table baru dari frame allocator */
        uint32_t frame = frame_alloc();
        table = (page_table_t*)(frame << 12);
        memset(table, 0, sizeof(page_table_t));
        
        // Set page directory entry
        dir->entries[vaddr.directory] = ((uint32_t)table & PAGE_ALIGN_MASK) | 
                                       PAGE_PRESENT | PAGE_WRITABLE | (flags & PAGE_USER);
    } else {
        // Get existing page table
        table = (page_table_t*)(pd_entry & PAGE_ALIGN_MASK);
    }
    
    // Set page table entry
    table->entries[vaddr.table] = (physical_addr & PAGE_ALIGN_MASK) | flags | PAGE_PRESENT;
    
    // Flush TLB for this page
    paging_flush_tlb_entry(virtual_addr);
}

// Unmap a virtual page from the specified directory
void paging_unmap_page(page_directory_t* dir, uint32_t virtual_addr) {
    virtual_address_t vaddr = { .value = virtual_addr };
    uint32_t pd_entry = dir->entries[vaddr.directory];
    if (!(pd_entry & PAGE_PRESENT)) return;
    page_table_t* table = (page_table_t*)(pd_entry & PAGE_ALIGN_MASK);
    table->entries[vaddr.table] = 0;
    paging_flush_tlb_entry(virtual_addr);
}

// Get physical address from virtual address
uint32_t paging_get_physical_address(page_directory_t* dir, uint32_t virtual_addr) {
    virtual_address_t vaddr = { .value = virtual_addr };
    
    // Check if page directory entry exists
    uint32_t pd_entry = dir->entries[vaddr.directory];
    if (!(pd_entry & PAGE_PRESENT)) {
        return 0; // Page not mapped
    }
    
    // Get page table
    page_table_t* table = (page_table_t*)(pd_entry & PAGE_ALIGN_MASK);
    
    // Check if page table entry exists
    uint32_t pt_entry = table->entries[vaddr.table];
    if (!(pt_entry & PAGE_PRESENT)) {
        return 0; // Page not mapped
    }
    
    // Return physical address
    return (pt_entry & PAGE_ALIGN_MASK) | vaddr.offset;
}

// Initialize paging for kernel
void paging_init(void) {
    printf("Initializing paging subsystem...\n");
    
    // Allocate kernel page directory (physical frame → phys_pd)
    uint32_t frame  = frame_alloc();
    uint32_t phys_pd = frame << 12;
    default_pd_phys = phys_pd; // Save physical base for later use
    kernel_page_directory = (page_directory_t*)phys_pd;
    memset(kernel_page_directory, 0, sizeof(*kernel_page_directory));
    
    // Identity map first 8MB for kernel init (0x000000 - 0x800000)
    // This ensures smooth transition when enabling paging
    for (uint32_t i = 0; i < 8 * 1024 * 1024; i += PAGE_SIZE) {
        paging_map_page(kernel_page_directory, i, i, 
                       PAGE_PRESENT | PAGE_WRITABLE);
    }
    
    // Map kernel to higher half (0xC0000000+)
    // Physical 0x100000-0x800000 -> Virtual 0xC0100000-0xC0800000
    for (uint32_t i = 0; i < 7 * 1024 * 1024; i += PAGE_SIZE) {
        paging_map_page(kernel_page_directory, 
                       KERNEL_VIRTUAL_BASE + 0x100000 + i,
                       0x100000 + i,
                       PAGE_PRESENT | PAGE_WRITABLE);
    }
    
    // Map kernel heap area with placeholder pages
    for (uint32_t off = 0; off < 0x01000000; off += PAGE_SIZE) {
        paging_map_page(kernel_page_directory,
                        KERNEL_HEAP_BASE + off,
                        0,  // placeholder physical address
                        PAGE_PRESENT | PAGE_WRITABLE);
    }
    
    // Map VGA buffer (identity and higher half)
    paging_map_page(kernel_page_directory, 0xB8000, 0xB8000, 
                   PAGE_PRESENT | PAGE_WRITABLE);
    paging_map_page(kernel_page_directory, KERNEL_VIRTUAL_BASE + 0xB8000, 0xB8000,
                   PAGE_PRESENT | PAGE_WRITABLE);
    
    // Set up page fault handler
    set_interrupt_gate(14, page_fault_handler_asm, 0);
    
    // Load page directory (pakai physical base yang disimpan)
    paging_switch_physical(default_pd_phys);
    
    // Enable paging
    paging_enable();
    
    printf("Paging enabled with higher-half kernel mapping\n");
    
    // After paging is enabled, we should jump to higher half
    // This requires updating kernel code to use higher addresses
}

// Page fault handler
void page_fault_handler(struct InterruptFrame* frame) {
    uint32_t faulting_address;
    __asm__ volatile("mov %%cr2, %0" : "=r"(faulting_address));
    
    // Error code tells us what happened
    int present = frame->error_code & 0x1;   // Page not present
    int write = frame->error_code & 0x2;     // Write operation
    int user = frame->error_code & 0x4;      // User mode
    int reserved = frame->error_code & 0x8;  // Reserved bits set
    int fetch = frame->error_code & 0x10;    // Instruction fetch
    
    printf("\n!!! PAGE FAULT !!!\n");
    printf("Faulting address: 0x%x\n", faulting_address);
    printf("Error code: 0x%x\n", frame->error_code);
    printf("  [%s] %s %s %s %s\n",
           present ? "present" : "not present",
           write ? "write" : "read",
           user ? "user-mode" : "kernel-mode",
           reserved ? "reserved" : "",
           fetch ? "instruction-fetch" : "");
    printf("EIP: 0x%x\n", frame->eip);
    
    // For now, panic
    printf("System halted.\n");
    while(1);
}