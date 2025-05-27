#ifndef _MUTEX_H
#define _MUTEX_H

#include <stdint.h>
#include <stdbool.h>

// Simple spinlock mutex for kernel use
typedef struct {
    volatile uint32_t locked;
    uint32_t owner_pid;
    const char* name;  // For debugging
} mutex_t;

// Mutex functions
void mutex_init(mutex_t* mutex, const char* name);
void mutex_lock(mutex_t* mutex);
void mutex_unlock(mutex_t* mutex);
bool mutex_trylock(mutex_t* mutex);

// Disable/enable interrupts for critical sections
uint32_t disable_interrupts(void);
void restore_interrupts(uint32_t flags);

// Critical section macros
#define CRITICAL_SECTION_START() uint32_t __flags = disable_interrupts()
#define CRITICAL_SECTION_END() restore_interrupts(__flags)

#endif
