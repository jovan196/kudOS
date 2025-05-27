#include "header/scheduler.h"
#include "header/process.h"
#include "header/mutex.h"
#include "header/kprintf.h"
#include "header/cpu/gdt.h"
#include "header/paging.h"
#include "header/interrupt.h"
#include "header/cpu/idt.h"
#include "header/memory.h"
#include <stddef.h>

// Scheduler state
static scheduler_queue_t ready_queue;
static scheduler_queue_t blocked_queue;
static process_t* idle_process = NULL;
static volatile uint32_t scheduler_ticks = 0;
volatile bool scheduler_enabled = false;  // Remove static to make it global
static mutex_t scheduler_mutex;

// External declarations
extern process_t* process_table[MAX_PROCESSES];
extern process_t* current_process;
extern page_directory_t* kernel_page_directory;

// Timer interrupt frequency (PIT at ~100Hz)
#define SCHEDULER_FREQUENCY 100
#define TIME_SLICE_TICKS    10   // 100ms time slices

// Queue operations
static void queue_init(scheduler_queue_t* queue) {
    queue->head = NULL;
    queue->tail = NULL;
    queue->count = 0;
}

static void queue_enqueue(scheduler_queue_t* queue, process_t* process) {
    if (!process) return;
    
    process->next = NULL;
    
    if (queue->tail) {
        queue->tail->next = process;
    } else {
        queue->head = process;
    }
    
    queue->tail = process;
    queue->count++;
}

static process_t* queue_dequeue(scheduler_queue_t* queue) {
    if (!queue->head) return NULL;
    
    process_t* process = queue->head;
    queue->head = queue->head->next;
    
    if (!queue->head) {
        queue->tail = NULL;
    }
    
    queue->count--;
    process->next = NULL;
    return process;
}

static void queue_remove(scheduler_queue_t* queue, process_t* process) {
    if (!queue->head || !process) return;
    
    if (queue->head == process) {
        queue_dequeue(queue);
        return;
    }
    
    process_t* curr = queue->head;
    while (curr->next && curr->next != process) {
        curr = curr->next;
    }
    
    if (curr->next == process) {
        curr->next = process->next;
        if (queue->tail == process) {
            queue->tail = curr;
        }
        queue->count--;
        process->next = NULL;
    }
}

void scheduler_init(void) {
    // Initialize scheduler queues
    queue_init(&ready_queue);
    queue_init(&blocked_queue);
    
    // Initialize scheduler mutex
    mutex_init(&scheduler_mutex, "scheduler");
    
    // Create idle process
    idle_process = process_create("idle");
    if (!idle_process) {
        printf("PANIC: Failed to create idle process\n");
        while(1) __asm__ volatile("hlt");
    }
    
    idle_process->state = PROCESS_READY;
    idle_process->priority = 0; // Lowest priority
    
    // Set up idle process to just halt and wait for interrupts
    // We'll use the kernel page directory for idle process
    idle_process->page_directory = kernel_page_directory;
    
    printf("Scheduler initialized with idle process (PID %d)\n", idle_process->pid);
    
    // Set up timer interrupt for preemptive scheduling
    scheduler_setup_timer();
    
    scheduler_enabled = true;
}

void scheduler_setup_timer(void) {
    // Configure PIT (Programmable Interval Timer) for scheduler
    setup_pit_timer(SCHEDULER_FREQUENCY);
    
    // Set up timer interrupt handler
    set_interrupt_gate(0x20, timer_interrupt_handler_asm, 0);
    
    // Enable timer interrupt (IRQ 0)
    activate_timer_interrupt();
    
    printf("Scheduler timer configured at %d Hz\n", SCHEDULER_FREQUENCY);
}

void scheduler_add_process(process_t* process) {
    if (!process || !scheduler_enabled) return;
    
    mutex_lock(&scheduler_mutex);
    
    if (process->state == PROCESS_READY) {
        queue_enqueue(&ready_queue, process);
        printf("Process %d (%s) added to ready queue\n", process->pid, process->name);
    } else if (process->state == PROCESS_BLOCKED) {
        queue_enqueue(&blocked_queue, process);
        printf("Process %d (%s) added to blocked queue\n", process->pid, process->name);
    }
    
    mutex_unlock(&scheduler_mutex);
}

void scheduler_remove_process(process_t* process) {
    if (!process || !scheduler_enabled) return;
    
    mutex_lock(&scheduler_mutex);
    
    queue_remove(&ready_queue, process);
    queue_remove(&blocked_queue, process);
    
    printf("Process %d (%s) removed from scheduler queues\n", process->pid, process->name);
    
    mutex_unlock(&scheduler_mutex);
}

void scheduler_block_process(process_t* process) {
    if (!process || !scheduler_enabled) return;
    
    mutex_lock(&scheduler_mutex);
    
    if (process->state == PROCESS_RUNNING) {
        process->state = PROCESS_BLOCKED;
        queue_enqueue(&blocked_queue, process);
        printf("Process %d (%s) blocked\n", process->pid, process->name);
    }
    
    mutex_unlock(&scheduler_mutex);
}

void scheduler_unblock_process(process_t* process) {
    if (!process || !scheduler_enabled) return;
    
    mutex_lock(&scheduler_mutex);
    
    if (process->state == PROCESS_BLOCKED) {
        queue_remove(&blocked_queue, process);
        process->state = PROCESS_READY;
        queue_enqueue(&ready_queue, process);
        printf("Process %d (%s) unblocked\n", process->pid, process->name);
    }
    
    mutex_unlock(&scheduler_mutex);
}

process_t* scheduler_get_next_process(void) {
    if (!scheduler_enabled) return current_process;
    
    mutex_lock(&scheduler_mutex);
    
    process_t* next = NULL;
    
    // Try to get next ready process
    if (ready_queue.head) {
        next = queue_dequeue(&ready_queue);
    } else if (idle_process && idle_process->state == PROCESS_READY) {
        // No ready processes, run idle
        next = idle_process;
    }
    
    mutex_unlock(&scheduler_mutex);
    
    return next ? next : current_process;
}

void scheduler_yield(void) {
    if (!scheduler_enabled) return;
    
    // Voluntary yield - current process gives up CPU
    if (current_process && current_process->state == PROCESS_RUNNING) {
        current_process->state = PROCESS_READY;
        scheduler_add_process(current_process);
    }
    
    // Trigger scheduling
    schedule();
}

void schedule(void) {
    if (!scheduler_enabled) return;
    
    process_t* next = scheduler_get_next_process();
    
    if (next && next != current_process) {
        process_switch(next);
    }
}

void process_switch(process_t* next) {
    if (!next || next == current_process) return;
    
    CRITICAL_SECTION_START();
    
    process_t* prev = current_process;
    
    // Save current process state if it exists
    if (prev && prev->state == PROCESS_RUNNING) {
        // CPU context is saved by interrupt handler
        // Just update state
        if (prev != idle_process) {
            prev->state = PROCESS_READY;
            scheduler_add_process(prev);
        }
    }
    
    // Switch to next process
    current_process = next;
    next->state = PROCESS_RUNNING;
    
    // Update TSS with new kernel stack
    gdt_set_kernel_stack(next->kernel_stack_top);
    
    // Switch page directory
    paging_switch_directory(next->page_directory);
    
    printf("Context switch: PID %u (%s) -> PID %u (%s)\n",
           prev ? prev->pid : (uint32_t)-1, prev ? prev->name : "none",
           next->pid, next->name);
    
    CRITICAL_SECTION_END();
}

void scheduler_timer_tick(void) {
    if (!scheduler_enabled) return;
    
    scheduler_ticks++;
    
    // Update process runtime statistics
    if (current_process) {
        current_process->runtime++;
    }
    
    // Check for time slice expiration
    if (current_process && 
        current_process != idle_process &&
        (scheduler_ticks % TIME_SLICE_TICKS) == 0) {
        
        // Time slice expired - preempt current process
        printf("Time slice expired for PID %d (%s)\n", 
               current_process->pid, current_process->name);
        
        scheduler_preempt();
    }
}

void scheduler_preempt(void) {
    if (!scheduler_enabled || !current_process) return;
    
    // Move current process back to ready queue
    if (current_process->state == PROCESS_RUNNING && current_process != idle_process) {
        current_process->state = PROCESS_READY;
        scheduler_add_process(current_process);
    }
    
    // Schedule next process
    schedule();
}

void scheduler_exit_process(process_t* process) {
    if (!process || !scheduler_enabled) return;
    
    mutex_lock(&scheduler_mutex);
    
    // Remove from all queues
    queue_remove(&ready_queue, process);
    queue_remove(&blocked_queue, process);
    
    // Mark as zombie
    process->state = PROCESS_ZOMBIE;
    
    printf("Process %d (%s) marked as zombie\n", process->pid, process->name);
    
    mutex_unlock(&scheduler_mutex);
    
    // If this is the current process, schedule next
    if (process == current_process) {
        current_process = NULL;
        schedule();
    }
}

void scheduler_cleanup_zombie(process_t* process) {
    if (!process || process->state != PROCESS_ZOMBIE) return;
    
    printf("Cleaning up zombie process %d (%s)\n", process->pid, process->name);
    
    // Free process resources
    // TODO: Free page directory, memory, file descriptors, etc.
    
    // Remove from process table
    if (process->pid < MAX_PROCESSES) {
        process_table[process->pid] = NULL;
    }
    
    // Free kernel stack
    if (process->kernel_stack_bottom) {
        memory_free((void*)process->kernel_stack_bottom);
    }
    
    // Free process structure
    memory_free(process);
}

void scheduler_print_stats(void) {
    printf("\n=== Scheduler Statistics ===\n");
    printf("Scheduler enabled: %s\n", scheduler_enabled ? "yes" : "no");
    printf("Total ticks: %u\n", scheduler_ticks);
    printf("Ready queue: %u processes\n", ready_queue.count);
    printf("Blocked queue: %u processes\n", blocked_queue.count);
    
    if (current_process) {
        printf("Current process: PID %d (%s), runtime: %u\n",
               current_process->pid, current_process->name, current_process->runtime);
    } else {
        printf("No current process\n");
    }
    
    if (idle_process) {
        printf("Idle process: PID %d, runtime: %u\n",
               idle_process->pid, idle_process->runtime);
    }
    
    printf("============================\n\n");
}

// Assembly wrapper for timer interrupt - to be implemented in assembly
