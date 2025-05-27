#ifndef PROCESS_H
#define PROCESS_H

#include <stdint.h>
#include "header/paging.h"  // Include paging.h to get page_directory_t definition

// Process states
typedef enum {
    PROCESS_READY,
    PROCESS_RUNNING,
    PROCESS_BLOCKED,
    PROCESS_ZOMBIE
} process_state_t;

// Process structure
typedef struct process {
    uint32_t pid;                      // Process ID
    uint32_t parent_pid;               // Parent process ID
    char name[32];                     // Process name
    process_state_t state;             // Current state
    
    // Memory management
    page_directory_t* page_directory;  // Process page directory
    uint32_t entry_point;              // Program entry point
    
    // Stack pointers
    uint32_t esp;                      // Stack pointer
    uint32_t ebp;                      // Base pointer
    uint32_t kernel_stack_top;         // Top of kernel stack
    uint32_t kernel_stack_bottom;      // Bottom of kernel stack
    uint32_t user_stack_top;           // Top of user stack  
    uint32_t user_stack_bottom;        // Bottom of user stack
    
    // Process accounting
    uint32_t exit_status;              // Exit status code
    uint64_t cpu_time;                 // CPU time used
    
} process_t;

// Maximum number of processes
#define MAX_PROCESSES 256

// Kernel stack size
#define KERNEL_STACK_SIZE 8192

// Note: USER_STACK_SIZE is already defined in paging.h

// Global process table
extern process_t* process_table[MAX_PROCESSES];
extern process_t* current_process;

// Process management functions
void process_init(void);
process_t* process_create(const char* name);
int process_setup_user_memory(process_t* proc);
int process_load_program(process_t* proc, const void* program_data, uint32_t size);
void process_create_test_program(process_t* proc);
void process_jump_to_usermode(uint32_t entry_point, uint32_t user_stack);
void process_launch_test(void);

#endif // PROCESS_H