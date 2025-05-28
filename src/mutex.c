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
    // Simple spinlock without complex interrupt handling
    while (__atomic_test_and_set(&mutex->locked, __ATOMIC_ACQUIRE)) {
        // Just pause, don't mess with interrupts in early kernel
        __asm__ volatile("pause");
    }
    
    // Set owner
    mutex->owner_pid = current_process ? current_process->pid : 0;
}

void mutex_unlock(mutex_t* mutex) {
    mutex->owner_pid = 0;
    __atomic_clear(&mutex->locked, __ATOMIC_RELEASE);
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