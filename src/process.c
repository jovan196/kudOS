#include "header/process.h"
#include "header/memory.h"
#include "header/paging.h"
#include "header/cpu/gdt.h"
#include "header/kprintf.h"
#include "header/stdlib/string.h"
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