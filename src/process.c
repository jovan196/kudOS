#include "header/process.h"
#include "header/memory.h"
#include "header/paging.h"
#include "header/cpu/gdt.h"
#include "header/kprintf.h"
#include "header/stdlib/string.h"
#include "header/scheduler.h"
#include <string.h>


process_t* process_table[MAX_PROCESSES];
process_t* current_process = NULL;
static uint32_t next_pid = 1;

void process_init(void) {
    memset(process_table, 0, sizeof(process_table));
    
    // Create kernel process (PID 0)
    process_t* kernel_proc = (process_t*)memory_alloc(sizeof(process_t));
    if (!kernel_proc) {
        printf("PANIC: out of kernel heap while creating kernel_proc\n");
        while (1);
    }
    memset(kernel_proc, 0, sizeof(process_t));
    
    kernel_proc->pid = 0;
    kernel_proc->parent_pid = 0;
    kernel_proc->state = PROCESS_RUNNING;
    kernel_proc->page_directory = kernel_page_directory;
    strcpy(kernel_proc->name, "kernel");
    
    process_table[0] = kernel_proc;
    current_process = kernel_proc;
    
    printf("Process management initialized\n");
}

process_t* process_create(const char* name) {
    // Find free slot
    int slot = -1;
    for (int i = 1; i < MAX_PROCESSES; i++) {
        if (!process_table[i]) {
            slot = i;
            break;
        }
    }
    
    if (slot == -1) {
        printf("No free process slots\n");
        return NULL;
    }
    
    // Allocate process structure
    process_t* proc = (process_t*)memory_alloc(sizeof(process_t));
    if (!proc) return NULL;
    
    memset(proc, 0, sizeof(process_t));
    
    // Initialize process
    proc->pid = next_pid++;
    proc->parent_pid = current_process->pid;
    proc->state = PROCESS_READY;
    strncpy(proc->name, name, 31);
    proc->name[31] = '\0';
    
    // Initialize scheduler fields
    proc->priority = 10;  // Default priority
    proc->runtime = 0;
    proc->next = NULL;
   
    // Create page directory for process
    proc->page_directory = paging_create_directory();
    if (!proc->page_directory) {
        memory_free(proc);
        return NULL;
    }
   
    // Allocate kernel stack for this process
    proc->kernel_stack_bottom = (uint32_t)memory_alloc(KERNEL_STACK_SIZE);
    if (!proc->kernel_stack_bottom) {
        // TODO: Free page directory
        memory_free(proc);
        return NULL;
    }
    proc->kernel_stack_top = proc->kernel_stack_bottom + KERNEL_STACK_SIZE;
   
    // Initialize stack pointer to top of kernel stack
    proc->esp = proc->kernel_stack_top;
    proc->ebp = proc->kernel_stack_top;
   
    process_table[slot] = proc;
   
    printf("Created process %d: %s\n", proc->pid, proc->name);
    return proc;
}

// Switch to usermode (ring 3)
void process_jump_to_usermode(uint32_t entry_point, uint32_t user_stack) {
    // Set kernel stack in TSS for when we return from usermode
    gdt_set_kernel_stack(current_process->kernel_stack_top);
   
    // Use inline assembly to switch to user mode
    __asm__ volatile(
        "movl %0, %%eax\n"      // User data segment selector
        "movw %%ax, %%ds\n"
        "movw %%ax, %%es\n"
        "movw %%ax, %%fs\n"
        "movw %%ax, %%gs\n"
       
        "pushl %0\n"            // Stack segment (SS)
        "pushl %1\n"            // Stack pointer (ESP)
        "pushfl\n"              // EFLAGS
        "popl %%eax\n"
        "orl $0x200, %%eax\n"   // Enable interrupts
        "pushl %%eax\n"
        "pushl %2\n"            // Code segment (CS)
        "pushl %3\n"            // Instruction pointer (EIP)
       
        "iret\n"
        : 
        : "r"(GDT_USER_DATA_SEGMENT_SELECTOR | 3),  // Ring 3 data
          "r"(user_stack),
          "r"(GDT_USER_CODE_SEGMENT_SELECTOR | 3),  // Ring 3 code
          "r"(entry_point)
        : "eax"
    );
}

// ELF header structure
typedef struct {
    uint8_t  e_ident[16];    // Magic number and other info
    uint16_t e_type;         // Object file type
    uint16_t e_machine;      // Architecture
    uint32_t e_version;      // Object file version
    uint32_t e_entry;        // Entry point virtual address
    uint32_t e_phoff;        // Program header table file offset
    uint32_t e_shoff;        // Section header table file offset
    uint32_t e_flags;        // Processor-specific flags
    uint16_t e_ehsize;       // ELF header size in bytes
    uint16_t e_phentsize;    // Program header table entry size
    uint16_t e_phnum;        // Program header table entry count
    uint16_t e_shentsize;    // Section header table entry size
    uint16_t e_shnum;        // Section header table entry count
    uint16_t e_shstrndx;     // Section header string table index
} __attribute__((packed)) elf_header_t;

// Program header structure
typedef struct {
    uint32_t p_type;         // Segment type
    uint32_t p_offset;       // Segment file offset
    uint32_t p_vaddr;        // Segment virtual address
    uint32_t p_paddr;        // Segment physical address
    uint32_t p_filesz;       // Segment size in file
    uint32_t p_memsz;        // Segment size in memory
    uint32_t p_flags;        // Segment flags
    uint32_t p_align;        // Segment alignment
} __attribute__((packed)) elf_program_header_t;

// ELF constants
#define ELF_MAGIC 0x464C457F  // 0x7F followed by "ELF"
#define PT_LOAD 1             // Loadable program segment

// Load ELF binary into process memory space
int process_load_elf(process_t* proc, void* elf_data) {
    if (!proc || !elf_data) return -1;
    
    elf_header_t* elf_header = (elf_header_t*)elf_data;
    
    // Verify ELF magic number
    uint32_t* magic = (uint32_t*)elf_header->e_ident;
    if (*magic != ELF_MAGIC) {
        printf("Invalid ELF magic number: 0x%x\n", *magic);
        return -1;
    }
    
    // Check if it's 32-bit ELF
    if (elf_header->e_ident[4] != 1) {
        printf("Not a 32-bit ELF file\n");
        return -1;
    }
    
    printf("Loading ELF: entry=0x%x, phnum=%d\n", 
           elf_header->e_entry, elf_header->e_phnum);
    
    // Switch to process page directory for memory mapping
    page_directory_t* old_dir = current_page_directory;
    paging_switch_directory(proc->page_directory);
    
    // Load program segments
    elf_program_header_t* ph = (elf_program_header_t*)((uint8_t*)elf_data + elf_header->e_phoff);
    
    for (int i = 0; i < elf_header->e_phnum; i++) {
        if (ph[i].p_type == PT_LOAD) {
            printf("Loading segment %d: vaddr=0x%x, filesz=%d, memsz=%d\n",
                   i, ph[i].p_vaddr, ph[i].p_filesz, ph[i].p_memsz);
            
            // Allocate physical pages for this segment
            uint32_t pages_needed = (ph[i].p_memsz + PAGE_SIZE - 1) / PAGE_SIZE;
            uint32_t segment_start = ph[i].p_vaddr & PAGE_ALIGN_MASK;
            
            for (uint32_t page = 0; page < pages_needed; page++) {
                uint32_t vaddr = segment_start + (page * PAGE_SIZE);
                uint32_t paddr = (uint32_t)memory_alloc(PAGE_SIZE);
                
                if (!paddr) {
                    printf("Failed to allocate physical memory for ELF segment\n");
                    paging_switch_directory(old_dir);
                    return -1;
                }
                
                // Map page with user permissions
                paging_map_page(proc->page_directory, vaddr, paddr, 
                               PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER);
            }
            
            // Copy segment data
            if (ph[i].p_filesz > 0) {
                uint8_t* dest = (uint8_t*)ph[i].p_vaddr;
                uint8_t* src = (uint8_t*)elf_data + ph[i].p_offset;
                memcpy(dest, src, ph[i].p_filesz);
            }
            
            // Zero remaining memory if memsz > filesz (BSS section)
            if (ph[i].p_memsz > ph[i].p_filesz) {
                uint8_t* zero_start = (uint8_t*)ph[i].p_vaddr + ph[i].p_filesz;
                uint32_t zero_size = ph[i].p_memsz - ph[i].p_filesz;
                memset(zero_start, 0, zero_size);
            }
        }
    }
    
    // Set up user stack (grows down from USER_STACK_TOP)
    uint32_t stack_pages = USER_STACK_SIZE / PAGE_SIZE;
    for (uint32_t page = 0; page < stack_pages; page++) {
        uint32_t vaddr = USER_STACK_TOP - USER_STACK_SIZE + (page * PAGE_SIZE);
        uint32_t paddr = (uint32_t)memory_alloc(PAGE_SIZE);
        
        if (!paddr) {
            printf("Failed to allocate stack memory\n");
            paging_switch_directory(old_dir);
            return -1;
        }
        
        paging_map_page(proc->page_directory, vaddr, paddr,
                       PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER);
    }
    
    // Restore original page directory
    paging_switch_directory(old_dir);
    
    // Set process entry point
    proc->eip = elf_header->e_entry;
    
    printf("ELF loaded successfully. Entry point: 0x%x\n", proc->eip);
    return 0;
}

// Launch user process
int process_launch_user(process_t* proc) {
    if (!proc) return -1;
    
    // Set current process
    current_process = proc;
    proc->state = PROCESS_RUNNING;
    
    // Add process to scheduler (it will be scheduled when the timer fires)
    // For the initial process, we start it directly and let the scheduler 
    // take over on the first timer interrupt
    
    // Switch to process page directory
    paging_switch_directory(proc->page_directory);
    
    // Jump to user mode - scheduler will take over via timer interrupts
    uint32_t user_stack = USER_STACK_TOP - 16; // Leave some space at top
    process_jump_to_usermode(proc->eip, user_stack);
    
    // Should not return
    return 0;
}