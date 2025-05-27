#ifndef _PROCESS_H
#define _PROCESS_H

#include <stdint.h>
#include "paging.h"

#define MAX_PROCESSES 64
#define KERNEL_STACK_SIZE 8192
#define USER_STACK_SIZE 65536
#define USER_STACK_TOP 0xC0000000  // User stack grows down from here

typedef enum {
    PROCESS_READY,
    PROCESS_RUNNING,
    PROCESS_BLOCKED,
    PROCESS_ZOMBIE,
    PROCESS_DEAD
} process_state_t;

typedef struct process {
    uint32_t pid;
    uint32_t parent_pid;
    process_state_t state;
    
    // CPU context
    uint32_t esp;      // Stack pointer
    uint32_t ebp;      // Base pointer
    uint32_t eip;      // Instruction pointer
    uint32_t eflags;
    
    // Memory management
    page_directory_t* page_directory;
    uint32_t brk;      // Program break (heap end)
    
    // Kernel stack for this process
    uint32_t kernel_stack_bottom;
    uint32_t kernel_stack_top;
    
    // Process name
    char name[32];
    
    // Exit status
    int exit_status;
    
    // Scheduler-related fields
    uint32_t priority;        // Process priority (higher = more important)
    uint32_t runtime;         // CPU time consumed (in ticks)
    struct process* next;     // Next process in scheduler queue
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

// Load and execute user program
int process_load_elf(process_t* proc, void* elf_data);
int process_launch_user(process_t* proc);
void process_jump_to_usermode(uint32_t entry_point, uint32_t user_stack);

#endif