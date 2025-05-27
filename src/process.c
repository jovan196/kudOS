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
        printf("Failed to create page directory for process %s\n", name);
        memory_free(proc);
        return NULL;
    }
   
    // Allocate kernel stack for this process
    proc->kernel_stack_bottom = (uint32_t)memory_alloc(KERNEL_STACK_SIZE);
    if (!proc->kernel_stack_bottom) {
        printf("Failed to allocate kernel stack for process %s\n", name);
        // TODO: Free page directory
        memory_free(proc);
        return NULL;
    }
    proc->kernel_stack_top = proc->kernel_stack_bottom + KERNEL_STACK_SIZE;
   
    // Initialize stack pointer to top of kernel stack
    proc->esp = proc->kernel_stack_top;
    proc->ebp = proc->kernel_stack_top;
   
    // Set up user memory regions
    if (process_setup_user_memory(proc) != 0) {
        printf("Failed to setup user memory for process %s\n", name);
        memory_free((void*)proc->kernel_stack_bottom);
        memory_free(proc);
        return NULL;
    }
   
    process_table[slot] = proc;
   
    printf("Created process %d: %s\n", proc->pid, proc->name);
    return proc;
}

// Set up user memory regions for a process
int process_setup_user_memory(process_t* proc) {
    printf("Setting up user memory for process %s (PID %d)\n", proc->name, proc->pid);
    
    // Map user code segment (4 pages = 16KB)
    if (paging_map_user_pages(proc->page_directory, USER_VIRTUAL_BASE, 
                             4 * PAGE_SIZE, PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER) != 0) {
        printf("Failed to map user code segment\n");
        return -1;
    }
    
    // Map user heap (16 pages = 64KB)
    if (paging_map_user_pages(proc->page_directory, USER_HEAP_BASE, 
                             16 * PAGE_SIZE, PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER) != 0) {
        printf("Failed to map user heap\n");
        return -1;
    }
    
    // Map user stack (2 pages = 8KB)
    if (paging_map_user_pages(proc->page_directory, USER_STACK_BASE, 
                             USER_STACK_SIZE, PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER) != 0) {
        printf("Failed to map user stack\n");
        return -1;
    }
    
    // Set user stack pointer
    proc->user_stack_top = USER_STACK_BASE + USER_STACK_SIZE;
    proc->user_stack_bottom = USER_STACK_BASE;
    
    printf("User memory setup complete:\n");
    printf("  Code: 0x%x - 0x%x\n", USER_VIRTUAL_BASE, USER_VIRTUAL_BASE + 4 * PAGE_SIZE);
    printf("  Heap: 0x%x - 0x%x\n", USER_HEAP_BASE, USER_HEAP_BASE + 16 * PAGE_SIZE);
    printf("  Stack: 0x%x - 0x%x\n", USER_STACK_BASE, USER_STACK_BASE + USER_STACK_SIZE);
    
    return 0;
}

// Load user program data into process memory
int process_load_program(process_t* proc, const void* program_data, uint32_t size) {
    if (!proc || !program_data || size == 0) {
        return -1;
    }
    
    printf("Loading program data (size: %u bytes) into process %s\n", size, proc->name);
    
    // Switch to process page directory temporarily to access user memory
    page_directory_t* old_dir = current_page_directory;
    paging_switch_directory(proc->page_directory);
    
    // Copy program data to user virtual address
    uint32_t copy_size = size;
    if (copy_size > 4 * PAGE_SIZE) {
        copy_size = 4 * PAGE_SIZE; // Limit to available code space
        printf("Warning: Program size truncated to %u bytes\n", copy_size);
    }
    
    // Check if the user virtual address is properly mapped
    if (!paging_is_mapped(proc->page_directory, USER_VIRTUAL_BASE)) {
        printf("Error: User virtual base not mapped!\n");
        paging_switch_directory(old_dir);
        return -1;
    }
    
    // Copy the data
    memcpy((void*)USER_VIRTUAL_BASE, program_data, copy_size);
    
    printf("Program loaded at virtual address 0x%x\n", USER_VIRTUAL_BASE);
    
    // Verify the copy - Fix the warning by using uint32_t for loop counter
    uint8_t* verify_ptr = (uint8_t*)USER_VIRTUAL_BASE;
    printf("First 8 bytes of loaded program: ");
    for (uint32_t i = 0; i < 8 && i < copy_size; i++) {
        printf("%02x ", verify_ptr[i]);
    }
    printf("\n");
    
    // Switch back to original page directory
    paging_switch_directory(old_dir);
    
    // Set program entry point
    proc->entry_point = USER_VIRTUAL_BASE;
    
    return 0;
}

// Create a simple test user program
void process_create_test_program(process_t* proc) {
    printf("Creating test user program for process %s\n", proc->name);
    
    // Simple user program that makes a syscall
    // This is x86 assembly code for:
    // mov eax, 4      ; SYS_WRITE
    // mov ebx, 1      ; stdout
    // mov ecx, msg    ; message pointer
    // mov edx, 21     ; message length
    // int 0x80        ; syscall
    // mov eax, 1      ; SYS_EXIT
    // mov ebx, 0      ; exit status
    // int 0x80        ; syscall
    // jmp $           ; infinite loop (safety)
    
    uint8_t test_program[] = {
        0xB8, 0x04, 0x00, 0x00, 0x00,  // mov eax, 4 (SYS_WRITE)
        0xBB, 0x01, 0x00, 0x00, 0x00,  // mov ebx, 1 (stdout)
        0xB9, 0x30, 0x80, 0x04, 0x08,  // mov ecx, 0x08048030 (message address)
        0xBA, 0x15, 0x00, 0x00, 0x00,  // mov edx, 21 (message length)
        0xCD, 0x80,                    // int 0x80 (syscall)
        0xB8, 0x01, 0x00, 0x00, 0x00,  // mov eax, 1 (SYS_EXIT)
        0xBB, 0x00, 0x00, 0x00, 0x00,  // mov ebx, 0 (exit status)
        0xCD, 0x80,                    // int 0x80 (syscall)
        0xEB, 0xFE,                    // jmp $ (infinite loop)
        // Message data at offset 0x30 (48 decimal)
        'H', 'e', 'l', 'l', 'o', ' ', 'f', 'r', 'o', 'm', ' ', 
        'u', 's', 'e', 'r', 's', 'p', 'a', 'c', 'e', '!', '\n'
    };
    
    // Load the test program
    if (process_load_program(proc, test_program, sizeof(test_program)) != 0) {
        printf("Failed to load test program\n");
        return;
    }
    
    printf("Test program loaded successfully\n");
}

// Switch to usermode (ring 3)
void process_jump_to_usermode(uint32_t entry_point, uint32_t user_stack) {
    printf("Jumping to usermode: entry=0x%x, stack=0x%x\n", entry_point, user_stack);
    
    // Set kernel stack in TSS for when we return from usermode
    if (current_process) {
        gdt_set_kernel_stack(current_process->kernel_stack_top);
        printf("Kernel stack set to 0x%x\n", current_process->kernel_stack_top);
    }
   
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

// Launch a test user process
void process_launch_test(void) {
    printf("\n=== Launching Test User Process ===\n");
    
    // Create a test process
    process_t* test_proc = process_create("test_user");
    if (!test_proc) {
        printf("Failed to create test process\n");
        return;
    }
    
    // Create test program
    process_create_test_program(test_proc);
    
    // Switch to the process
    current_process = test_proc;
    test_proc->state = PROCESS_RUNNING;
    
    // Switch to process page directory
    paging_switch_directory(test_proc->page_directory);
    
    printf("Switching to user process %s (PID %d)\n", test_proc->name, test_proc->pid);
    printf("Entry point: 0x%x\n", test_proc->entry_point);
    printf("User stack: 0x%x\n", test_proc->user_stack_top);
    
    // Jump to usermode
    process_jump_to_usermode(test_proc->entry_point, test_proc->user_stack_top);
    
    // Should not reach here
    printf("ERROR: Returned from usermode unexpectedly\n");
}