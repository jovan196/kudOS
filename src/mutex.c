#include "header/mutex.h"
#include "header/process.h"
#include "header/kprintf.h"

// Initialize a mutex
void mutex_init(mutex_t* mutex, const char* name) {
    mutex->locked = 0;
    mutex->owner_pid = 0;
    mutex->name = name;
}

// Disable interrupts and return previous state
uint32_t disable_interrupts(void) {
    uint32_t flags;
    __asm__ volatile("pushf; pop %0; cli" : "=r"(flags) : : "memory");
    return flags;
}

// Restore interrupt state
void restore_interrupts(uint32_t flags) {
    __asm__ volatile("push %0; popf" : : "r"(flags) : "memory", "cc");
}

// Lock mutex with spinlock
void mutex_lock(mutex_t* mutex) {
    uint32_t flags = disable_interrupts();
    
    // Spinlock with atomic test-and-set
    while (__sync_lock_test_and_set(&mutex->locked, 1)) {
        restore_interrupts(flags);
        
        // Yield CPU in busy wait (if scheduler exists)
        __asm__ volatile("pause"); // CPU hint for spinlock
        
        flags = disable_interrupts();
    }
    
    // Set owner
    mutex->owner_pid = current_process ? current_process->pid : 0;
    
    restore_interrupts(flags);
}

// Unlock mutex
void mutex_unlock(mutex_t* mutex) {
    uint32_t flags = disable_interrupts();
    
    // Verify ownership (debug check)
    uint32_t current_pid = current_process ? current_process->pid : 0;
    if (mutex->owner_pid != current_pid && mutex->owner_pid != 0) {
        printf("MUTEX ERROR: PID %d trying to unlock mutex '%s' owned by PID %d\n",
               current_pid, mutex->name, mutex->owner_pid);
    }
    
    mutex->owner_pid = 0;
    __sync_lock_release(&mutex->locked);
    
    restore_interrupts(flags);
}

// Try to lock without blocking
bool mutex_trylock(mutex_t* mutex) {
    uint32_t flags = disable_interrupts();
    
    bool success = !__sync_lock_test_and_set(&mutex->locked, 1);
    if (success) {
        mutex->owner_pid = current_process ? current_process->pid : 0;
    }
    
    restore_interrupts(flags);
    return success;
}
