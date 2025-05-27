
#ifndef _PROCESS_H
#define _PROCESS_H

#include <stdint.h>
#include <stdbool.h>
#include "paging.h" // Include paging.h instead of forward declaration

#define MAX_PROCESSES 64
#define KERNEL_STACK_SIZE 8192

typedef enum {
    PROCESS_UNUSED = 0,
    PROCESS_READY,
    PROCESS_RUNNING,
    PROCESS_BLOCKED,
    PROCESS_ZOMBIE
} process_state_t;

typedef struct process {
    uint32_t pid;
    uint32_t parent_pid;
    process_state_t state;
    char name[32];
    
    // Memory management
    page_directory_t* page_directory;  // Now properly defined from paging.h
    uint32_t kernel_stack_bottom;
    uint32_t kernel_stack_top;
    uint32_t user_stack_top;
    uint32_t user_stack_bottom;
    uint32_t entry_point;
    
    // CPU context
    uint32_t esp;      // Stack pointer
    uint32_t ebp;      // Base pointer
    uint32_t eip;      // Instruction pointer
    uint32_t eax, ebx, ecx, edx, esi, edi;  // General purpose registers
    uint32_t eflags;
    
    // Process info
    int exit_status;
} process_t;

// Process table
extern process_t* process_table[MAX_PROCESSES];
extern process_t* current_process;

// Process management functions
void process_init(void);
process_t* process_create(const char* name);
void process_switch(process_t* next);
void process_exit(int status);
process_t* process_get_by_pid(uint32_t pid);
void schedule(void);

// User memory management functions
int process_setup_user_memory(process_t* proc);
int process_load_program(process_t* proc, const void* program_data, uint32_t size);
void process_create_test_program(process_t* proc);

// User mode switching
void process_jump_to_usermode(uint32_t entry_point, uint32_t user_stack);
void process_launch_test(void);

#endif // _PROCESS_H