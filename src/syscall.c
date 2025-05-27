#include "header/syscall.h"
#include "header/interrupt.h"
#include "header/cpu/idt.h"
#include "header/keyboard.h"
#include "header/kprintf.h"
#include "header/process.h"
#include "header/mutex.h"
#include "header/scheduler.h"
#include <stddef.h>

// Enhanced error codes following POSIX standards
#define EFAULT  14  // Bad address
#define EINVAL  22  // Invalid argument
#define EBADF    9  // Bad file descriptor
#define ENOSYS  38  // Function not implemented
#define EPERM    1  // Operation not permitted

// Forward declaration for the assembly syscall handler
extern void syscall_handler_asm(void);

// Syscall debugging/tracing
static bool syscall_debug = false;

// External scheduler state
extern volatile bool scheduler_enabled;

void syscall_set_debug(bool enable) {
    syscall_debug = enable;
}

void syscall_init(void) {
    // Set up INT 0x80 for system calls
    set_interrupt_gate(0x80, syscall_handler_asm, 3); // DPL=3 for user access
    printf("System call interface initialized (INT 0x80)\n");
    printf("Enhanced syscall features: pointer validation, error codes, security\n");
}

void syscall_handler(struct InterruptFrame* frame) {
    // System call number in EAX
    // Arguments in EBX, ECX, EDX, ESI, EDI
    // Return value goes in EAX
    
    if (syscall_debug) {
        printf("SYSCALL: #%d from PID %d\n", frame->eax, 
               current_process ? current_process->pid : 0);
    }
    
    // Store original EAX for debugging
    uint32_t syscall_num = frame->eax;
    
    switch (frame->eax) {
        case SYS_EXIT:
            sys_exit(frame->ebx);
            break;
            
        case SYS_WRITE:
            frame->eax = sys_write(frame->ebx, (const void*)frame->ecx, frame->edx);
            break;
            
        case SYS_READ:
            frame->eax = sys_read(frame->ebx, (void*)frame->ecx, frame->edx);
            break;
            
        case SYS_CONSOLE_WRITE:
            frame->eax = sys_console_write((const char*)frame->ebx, frame->ecx);
            break;
            
        case SYS_CONSOLE_READ:
            frame->eax = sys_console_read((char*)frame->ebx, frame->ecx);
            break;
            
        case SYS_GET_KEY:
            frame->eax = sys_get_key();
            break;
            
        case SYS_YIELD:
            frame->eax = sys_yield();
            break;
            
        case SYS_GETPID_EXT:
            frame->eax = sys_getpid_ext();
            break;
            
        default:
            printf("Unknown system call: %d\n", frame->eax);
            frame->eax = -ENOSYS;
            break;
    }
    
    if (syscall_debug && (int)frame->eax < 0) {
        printf("SYSCALL: #%d failed with error %d\n", syscall_num, -(int)frame->eax);
    }
}

// Enhanced user space address validation with comprehensive checks
static bool is_valid_user_pointer(const void* ptr, size_t size) {
    uint32_t addr = (uint32_t)ptr;
    uint32_t end_addr = addr + size;
    
    // Check for NULL pointer
    if (ptr == NULL) return false;
    
    // Check for overflow
    if (end_addr < addr) return false;
    
    // User space should be below kernel space (0xC0000000)
    // and above minimum user address (0x08048000)
    if (addr < 0x08048000 || end_addr >= 0xC0000000) {
        return false;
    }
    
    // Check for accessing NULL page (security enhancement)
    if (addr < 0x1000) return false;
    
    // TODO: Additional checks could include:
    // - Page table validation to ensure pages are mapped
    // - Read/write permission checking
    // - Process memory boundary validation
    
    return true;
}

// Enhanced system call implementations with proper error handling
int sys_console_write(const char* str, size_t len) {
    // Validate parameters
    if (len == 0) return 0;
    if (len > 4096) return -EINVAL; // Prevent excessive output
    
    // Validate user pointer
    if (!is_valid_user_pointer(str, len)) {
        return -EFAULT; // Invalid address
    }
    
    CRITICAL_SECTION_START();
    for (size_t i = 0; i < len; i++) {
        kputchar(str[i]);
    }
    CRITICAL_SECTION_END();
    
    return (int)len;
}

int sys_console_read(char* buf, size_t len) {
    // Validate parameters
    if (len == 0) return 0;
    if (len > 4096) return -EINVAL; // Prevent buffer overflow attacks
    
    if (!is_valid_user_pointer(buf, len)) {
        return -EFAULT; // Invalid address
    }
    
    // Enhanced input reading with timeout and proper synchronization
    size_t i = 0;
    uint32_t timeout_counter = 0;
    const uint32_t timeout_limit = 1000000; // Prevent infinite blocking
    
    while (i < len - 1) {
        keyboard_state_activate();
        
        // Wait for key with improved synchronization and timeout
        bool got_key = false;
        uint32_t wait_counter = 0;
        while (!got_key && wait_counter < timeout_limit) {
            CRITICAL_SECTION_START();
            got_key = (!keyboard_state.keyboard_input_on && keyboard_state.buffer_ready);
            CRITICAL_SECTION_END();
            
            if (!got_key) {
                __asm__ volatile("hlt"); // Save CPU cycles while waiting
                wait_counter++;
            }
        }
        
        if (!got_key) {
            keyboard_state_deactivate();
            return -EINVAL; // Timeout
        }
        
        char c;
        get_keyboard_buffer(&c);
        
        if (c == '\0') {
            timeout_counter++;
            if (timeout_counter > 1000) break; // Prevent infinite loop
            continue;
        }
        
        if (c == '\n' || c == '\r') {
            buf[i] = '\n';
            kputchar('\n'); // Echo newline
            i++;
            break;
        } else if (c == '\b' && i > 0) {
            i--;
            handle_backspace();
        } else if (c >= 32 && c <= 126) { // Printable ASCII only
            buf[i] = c;
            kputchar(c); // Echo character
            i++;
        }
        // Ignore non-printable characters for security
    }
    
    buf[i] = '\0';
    keyboard_state_deactivate();
    return (int)i;
}

int sys_get_key(void) {
    // Non-blocking key read with mutex protection
    bool got_key = false;
    char c = 0;
    
    if (mutex_trylock(&keyboard_mutex)) {
        if (keyboard_state.buffer_ready) {
            c = keyboard_state.keyboard_buffer;
            keyboard_state.buffer_ready = false;
            got_key = true;
        }
        mutex_unlock(&keyboard_mutex);
    }
    
    return got_key ? (int)c : -EINVAL; // Return error if no key available
}

void sys_exit(int status) {
    printf("Process exit requested with status %d\n", status);
    
    if (current_process) {
        CRITICAL_SECTION_START();
        
        printf("Process %d (%s) exited with status %d\n", 
               current_process->pid, current_process->name, status);
        current_process->exit_status = status;
        current_process->state = PROCESS_ZOMBIE;
        
        // Enhanced process cleanup
        // TODO: Implement proper process cleanup
        // - Free user pages using memory management
        // - Close file descriptors
        // - Notify parent process
        // - Remove from scheduler queue
        // - Clean up resources
        
        CRITICAL_SECTION_END();
        
        // Remove process from scheduler and mark as zombie
        scheduler_exit_process(current_process);
        
        printf("Process %d exited with status %d\n", current_process->pid, status);
        
        // Schedule next process - this should not return
        schedule();
        
    } else {
        printf("WARNING: sys_exit called with no current process!\n");
    }
    
    // Prevent returning to user space
    while(1) {
        __asm__ volatile("hlt");
    }
}

int sys_write(int fd, const void* buf, size_t count) {
    // Enhanced file descriptor validation
    if (fd < 0 || fd > 2) return -EBADF; // Only support stdin/stdout/stderr for now
    
    // Validate parameters
    if (count == 0) return 0;
    if (count > 65536) return -EINVAL; // Prevent excessive writes
    
    if (!is_valid_user_pointer(buf, count)) {
        return -EFAULT;
    }
    
    // For now, all writes go to console
    return sys_console_write((const char*)buf, count);
}

int sys_read(int fd, void* buf, size_t count) {
    // Enhanced file descriptor validation
    if (fd < 0 || fd > 2) return -EBADF; // Only support stdin/stdout/stderr for now
    
    // Validate parameters
    if (count == 0) return 0;
    if (count > 65536) return -EINVAL; // Prevent excessive reads
    
    if (!is_valid_user_pointer(buf, count)) {
        return -EFAULT;
    }
    
    // For now, all reads come from console
    return sys_console_read((char*)buf, count);
}

// New scheduler-related system calls
int sys_yield(void) {
    // Process voluntarily yields CPU to allow other processes to run
    if (current_process && scheduler_enabled) {
        printf("Process %d (%s) yielding CPU\n", current_process->pid, current_process->name);
        scheduler_yield();
        return 0;
    }
    return -EPERM; // No current process or scheduler not enabled
}

uint32_t sys_getpid_ext(void) {
    // Extended process information - for now just return current PID
    // In future could return process stats, priority, etc.
    if (current_process) {
        printf("Process info request: PID %d (%s), priority %d, runtime %d\n",
               current_process->pid, current_process->name, 
               current_process->priority, current_process->runtime);
        return current_process->pid;
    }
    return 0; // No current process
}