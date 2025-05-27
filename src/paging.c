#include "header/paging.h"
#include "header/memory.h"
#include "header/kprintf.h"
#include "header/interrupt.h"
#include "header/stdlib/string.h"
#include "header/cpu/idt.h"
#include "header/process.h" // Add this include for current_process

// Kernel virtual base address (higher half kernel at 3GB)
#define KERNEL_VIRTUAL_BASE 0xC0000000
#define KERNEL_HEAP_START   0xD0000000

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

// Create a new page directory (for processes)
page_directory_t* paging_create_directory(void) {
    // Allocate aligned page for directory
    page_directory_t* dir = (page_directory_t*)memory_alloc(sizeof(page_directory_t));
    if (!dir) return NULL;
    
    // Clear all entries
    memset(dir, 0, sizeof(page_directory_t));
    
    // Copy kernel mappings (upper 1GB) from kernel directory
    // This ensures kernel is always mapped in every process
    for (int i = 768; i < 1024; i++) { // Entries 768-1023 map 3GB-4GB
        dir->entries[i] = kernel_page_directory->entries[i];
    }
    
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
        // Allocate new page table
        table = (page_table_t*)memory_alloc(sizeof(page_table_t));
        if (!table) {
            printf("Failed to allocate page table for virtual addr 0x%x\n", virtual_addr);
            return;
        }
        memset(table, 0, sizeof(page_table_t));
        
        // Convert virtual address of page table to physical
        uint32_t table_phys = ((uint32_t)table - KERNEL_VIRTUAL_BASE);
        
        // Set page directory entry with USER flag if this is a user page
        uint32_t pd_flags = PAGE_PRESENT | PAGE_WRITABLE;
        if (flags & PAGE_USER) {
            pd_flags |= PAGE_USER;
        }
        dir->entries[vaddr.directory] = (table_phys & PAGE_ALIGN_MASK) | pd_flags;
    } else {
        // Get existing page table (convert back to virtual address)
        uint32_t table_phys = pd_entry & PAGE_ALIGN_MASK;
        table = (page_table_t*)(table_phys + KERNEL_VIRTUAL_BASE);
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
    
    uint32_t table_phys = pd_entry & PAGE_ALIGN_MASK;
    page_table_t* table = (page_table_t*)(table_phys + KERNEL_VIRTUAL_BASE);
    table->entries[vaddr.table] = 0;
    paging_flush_tlb_entry(virtual_addr);
}

// Allocate and map user pages for a process
int paging_map_user_pages(page_directory_t* dir, uint32_t virtual_start, 
                         uint32_t size, uint32_t flags) {
    printf("Mapping user pages: vaddr=0x%x, size=0x%x, flags=0x%x\n", 
           virtual_start, size, flags);
    
    uint32_t pages_needed = (size + PAGE_SIZE - 1) / PAGE_SIZE;
    
    for (uint32_t i = 0; i < pages_needed; i++) {
        uint32_t virtual_addr = virtual_start + (i * PAGE_SIZE);
        
        // Allocate a physical page
        void* phys_page = memory_alloc(PAGE_SIZE);
        if (!phys_page) {
            printf("Failed to allocate physical page %u for user mapping\n", i);
            return -1;
        }
        
        // Convert virtual address to physical
        uint32_t physical_addr = (uint32_t)phys_page - KERNEL_VIRTUAL_BASE;
        
        // Clear the page
        memset(phys_page, 0, PAGE_SIZE);
        
        // Map the page
        paging_map_page(dir, virtual_addr, physical_addr, flags);
        
        printf("  Mapped page %u: vaddr=0x%x -> paddr=0x%x\n", 
               i, virtual_addr, physical_addr);
    }
    
    return 0;
}

// Initialize paging for kernel
void paging_init(void) {
    printf("Initializing paging subsystem...\n");
    
    // Allocate kernel page directory
    kernel_page_directory = (page_directory_t*)memory_alloc(sizeof(page_directory_t));
    if (!kernel_page_directory) {
        printf("PANIC: Failed to allocate kernel page directory\n");
        while(1);
    }
    memset(kernel_page_directory, 0, sizeof(page_directory_t));
    
    printf("Kernel page directory allocated at 0x%x\n", (uint32_t)kernel_page_directory);
    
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
    
    // Map kernel heap area (16MB)
    for (uint32_t off = 0; off < 0x01000000; off += PAGE_SIZE) {
        paging_map_page(kernel_page_directory,
                        KERNEL_HEAP_BASE + off,
                        0x100000 + off, // Use physical memory starting from 1MB
                        PAGE_PRESENT | PAGE_WRITABLE);
    }
    
    // Map VGA buffer (identity and higher half)
    paging_map_page(kernel_page_directory, 0xB8000, 0xB8000, 
                   PAGE_PRESENT | PAGE_WRITABLE);
    paging_map_page(kernel_page_directory, KERNEL_VIRTUAL_BASE + 0xB8000, 0xB8000,
                   PAGE_PRESENT | PAGE_WRITABLE);
    
    // Set up page fault handler
    set_interrupt_gate(14, page_fault_handler_asm, 0);
    
    // Load page directory
    paging_switch_directory(kernel_page_directory);
    
    // Enable paging
    paging_enable();
    
    printf("Paging enabled with higher-half kernel mapping\n");
}

// Get physical address from virtual address
uint32_t paging_get_physical_addr(page_directory_t* dir, uint32_t virtual_addr) {
    virtual_address_t vaddr = { .value = virtual_addr };
    
    uint32_t pd_entry = dir->entries[vaddr.directory];
    if (!(pd_entry & PAGE_PRESENT)) {
        return 0; // Page not present
    }
    
    uint32_t table_phys = pd_entry & PAGE_ALIGN_MASK;
    page_table_t* table = (page_table_t*)(table_phys + KERNEL_VIRTUAL_BASE);
    
    uint32_t pt_entry = table->entries[vaddr.table];
    if (!(pt_entry & PAGE_PRESENT)) {
        return 0; // Page not present
    }
    
    return (pt_entry & PAGE_ALIGN_MASK) + (virtual_addr & 0xFFF);
}

// Check if a virtual address is mapped
bool paging_is_mapped(page_directory_t* dir, uint32_t virtual_addr) {
    return paging_get_physical_addr(dir, virtual_addr) != 0;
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
    printf("ESP: 0x%x\n", frame->esp);
    printf("Current process: %s\n", current_process ? current_process->name : "none");
    
    // Try to handle some common page faults
    if (!present && user) {
        printf("User page fault - attempting to handle...\n");
        
        // Check if this is in user address space
        if (faulting_address >= USER_VIRTUAL_BASE && faulting_address < USER_STACK_BASE) {
            printf("Faulting address is in user space, but page not mapped\n");
        } else if (faulting_address >= USER_STACK_BASE && faulting_address < KERNEL_VIRTUAL_BASE) {
            printf("Faulting address is in user stack area\n");
        }
    }
    
    // For now, panic on unhandled page faults
    printf("Unhandled page fault - system halted.\n");
    while(1) {
        __asm__ volatile("hlt");
    }
}

