#ifndef _PROCESS_H
#define _PROCESS_H

#include <stdint.h>
#include <stdbool.h>

#define MAX_PROCESSES 64
#define KERNEL_STACK_SIZE 8192
#define USER_STACK_SIZE 65536
#define USER_STACK_TOP 0xC0000000
#define TIME_SLICE_MS 10

// Process states - unified enum
typedef enum {
    PROCESS_UNUSED = 0,
    PROCESS_EMBRYO,
    PROCESS_READY,
    PROCESS_RUNNING,
    PROCESS_BLOCKED,
    PROCESS_SLEEPING,
    PROCESS_TERMINATED,
    PROCESS_ZOMBIE,
    PROCESS_DEAD
} process_state_t;

// CPU Context for complete context switching
typedef struct {
    uint32_t edi, esi, ebp, esp;
    uint32_t ebx, edx, ecx, eax;
    uint32_t eip, cs, eflags;
    uint32_t esp3, ss3;  // User stack
} cpu_context_t;

// Memory segments
typedef struct {
    uint32_t code_start, code_end;
    uint32_t data_start, data_end;
    uint32_t heap_start, heap_end;
    uint32_t stack_start, stack_end;
} memory_segments_t;

// Unified Process Control Block
typedef struct process {
    uint32_t pid;
    uint32_t parent_pid;
    char name[32];
    process_state_t state;
    
    // Scheduling
    uint32_t priority;
    uint32_t time_slice_remaining;
    uint32_t total_runtime;
    uint32_t last_scheduled;
    
    // CPU context for preemptive switching
    cpu_context_t context;
    uint32_t esp;      // Current stack pointer
    uint32_t ebp;      // Base pointer
    uint32_t eip;      // Instruction pointer
    uint32_t eflags;
    
    // Memory management
    void* page_directory;  // Can be page_directory_t* when paging.h available
    uint32_t pd_phys_base;
    uint32_t brk;      // Program break (heap end)
    memory_segments_t memory;
    
    // Stack management
    uint32_t kernel_stack_bottom;
    uint32_t kernel_stack_top;
    uint32_t user_stack_top;
    
    // Process tree
    struct process* parent;
    struct process* children[MAX_PROCESSES];
    int exit_status;
    
    // File descriptors
    void* file_table[32];
    
    // Scheduler queue
    struct process* next;
} process_t;

// Scheduler
typedef struct {
    process_t* ready_queue;
    process_t* running_process;
    uint32_t total_processes;
    uint32_t next_pid;
    bool preemption_enabled;
    uint32_t context_switches;
} scheduler_t;

// Process info for sys_ps - use int for state to match original syscall.h
typedef struct {
    uint32_t pid;
    int state;
    char name[32];
} process_info_t;

// CMOS time structure
typedef struct {
    uint8_t seconds;
    uint8_t minutes;
    uint8_t hours;
    uint8_t day;
    uint8_t month;
    uint8_t year;
} cmos_time_t;

// Global variables
extern scheduler_t scheduler;
extern process_t* process_table[MAX_PROCESSES];
extern process_t* current_process;

// Core process management
void process_init(void);
process_t* process_create(const char* name);
process_t* process_create_with_entry(const char* name, void* entry_point);
void process_destroy(process_t* proc);
void process_exit(int status);
process_t* process_get_by_pid(uint32_t pid);

// Scheduler functions
void scheduler_init(void);
void scheduler_add_process(process_t* proc);
void scheduler_remove_process(process_t* proc);
process_t* scheduler_next_process(void);
void scheduler_yield(void);
void schedule(void);
void scheduler_switch_to_next_process(void);

// Context switching
void context_switch(process_t* prev, process_t* next);
void save_context(cpu_context_t* context);
void restore_context(cpu_context_t* context);

// User mode support
int process_load_elf(process_t* proc, void* elf_data);
int process_launch_user(process_t* proc);
void process_jump_to_usermode(uint32_t entry_point, uint32_t user_stack);

// Timer and preemption
void timer_init(void);
void timer_handler(void);
uint32_t get_tick_count(void);
void preemptive_multitasking_init(void);

// Test processes
void init_process(void);
void test_process_1(void);
void test_process_2(void);

#endif