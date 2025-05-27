#include "header/syscall.h"
#include "header/interrupt.h"
#include "header/cpu/idt.h"
#include "header/keyboard.h"
#include "header/kprintf.h"
#include "header/process.h"
#include "header/paging.h"
#include "header/stdlib/string.h"
#include <stddef.h>

extern void syscall_handler_asm(void);

void syscall_init(void) {
    // Set up INT 0x80 for system calls
    set_interrupt_gate(0x80, syscall_handler_asm, 3); // DPL=3 for user access
    printf("System call interface initialized (INT 0x80)\n");
}

void syscall_handler(struct InterruptFrame* frame) {
    // System call number in EAX
    // Arguments in EBX, ECX, EDX, ESI, EDI
    // Return value goes in EAX
    
    // Debug output for syscall tracing
    printf("SYSCALL: num=%d, ebx=0x%x, ecx=0x%x, edx=0x%x\n", 
           frame->eax, frame->ebx, frame->ecx, frame->edx);
    
    switch (frame->eax) {
        case SYS_EXIT:
            printf("SYSCALL: SYS_EXIT called with status %d\n", frame->ebx);
            sys_exit(frame->ebx);
            break;
            
        case SYS_WRITE:
            printf("SYSCALL: SYS_WRITE called\n");
            frame->eax = sys_write(frame->ebx, (const void*)frame->ecx, frame->edx);
            printf("SYSCALL: SYS_WRITE returned %d\n", frame->eax);
            break;
            
        case SYS_READ:
            printf("SYSCALL: SYS_READ called\n");
            frame->eax = sys_read(frame->ebx, (void*)frame->ecx, frame->edx);
            printf("SYSCALL: SYS_READ returned %d\n", frame->eax);
            break;
            
        case SYS_CONSOLE_WRITE:
            printf("SYSCALL: SYS_CONSOLE_WRITE called\n");
            frame->eax = sys_console_write((const char*)frame->ebx, frame->ecx);
            break;
            
        case SYS_CONSOLE_READ:
            printf("SYSCALL: SYS_CONSOLE_READ called\n");
            frame->eax = sys_console_read((char*)frame->ebx, frame->ecx);
            break;
            
        case SYS_GET_KEY:
            printf("SYSCALL: SYS_GET_KEY called\n");
            frame->eax = sys_get_key();
            break;
            
        default:
            printf("Unknown system call: %d\n", frame->eax);
            frame->eax = -1;
            break;
    }
}

// Enhanced user space address validation
static bool is_valid_user_pointer(const void* ptr, size_t size) {
    uint32_t addr = (uint32_t)ptr;
    uint32_t end_addr = addr + size;
    
    // Check for overflow
    if (end_addr < addr) {
        printf("SYSCALL: Address overflow detected: addr=0x%x, size=%u\n", addr, size);
        return false;
    }
    
    // User space should be in valid user regions
    bool valid = false;
    
    // Check user code region (16KB)
    if (addr >= USER_VIRTUAL_BASE && end_addr <= USER_VIRTUAL_BASE + 16*1024) {
        valid = true;
        printf("SYSCALL: Address in user code region\n");
    }
    // Check user heap region (64KB)
    else if (addr >= USER_HEAP_BASE && end_addr <= USER_HEAP_BASE + 64*1024) {
        valid = true;
        printf("SYSCALL: Address in user heap region\n");
    }
    // Check user stack region (8KB)
    else if (addr >= USER_STACK_BASE && end_addr <= USER_STACK_BASE + USER_STACK_SIZE) {
        valid = true;
        printf("SYSCALL: Address in user stack region\n");
    }
    
    if (!valid) {
        printf("SYSCALL: Invalid user pointer: addr=0x%x, size=%u\n", addr, size);
        printf("SYSCALL: Valid regions - Code:0x%x-0x%x, Heap:0x%x-0x%x, Stack:0x%x-0x%x\n",
               USER_VIRTUAL_BASE, USER_VIRTUAL_BASE + 16*1024,
               USER_HEAP_BASE, USER_HEAP_BASE + 64*1024,
               USER_STACK_BASE, USER_STACK_BASE + USER_STACK_SIZE);
        return false;
    }
    
    // Verify the pages are actually mapped in current process
    if (current_process && current_process->page_directory) {
        for (uint32_t check_addr = addr & PAGE_ALIGN_MASK; 
             check_addr < ((end_addr + PAGE_SIZE - 1) & PAGE_ALIGN_MASK); 
             check_addr += PAGE_SIZE) {
            if (!paging_is_mapped(current_process->page_directory, check_addr)) {
                printf("SYSCALL: Unmapped user page at 0x%x\n", check_addr);
                return false;
            }
        }
        printf("SYSCALL: All pages mapped for address range\n");
    }
    
    return true;
}

// Copy data from user space to kernel space safely
static int copy_from_user(void* kernel_buf, const void* user_buf, size_t size) {
    if (!is_valid_user_pointer(user_buf, size)) {
        return -1;
    }
    
    // Switch to user page directory to access user memory
    page_directory_t* saved_dir = current_page_directory;
    if (current_process && current_process->page_directory != current_page_directory) {
        printf("SYSCALL: Switching to user page directory for memory access\n");
        paging_switch_directory(current_process->page_directory);
    }
    
    // Copy the data
    memcpy(kernel_buf, user_buf, size);
    
    // Switch back
    if (saved_dir != current_page_directory) {
        paging_switch_directory(saved_dir);
    }
    
    return 0;
}

// Copy data from kernel space to user space safely
static int copy_to_user(void* user_buf, const void* kernel_buf, size_t size) {
    if (!is_valid_user_pointer(user_buf, size)) {
        return -1;
    }
    
    // Switch to user page directory to access user memory
    page_directory_t* saved_dir = current_page_directory;
    if (current_process && current_process->page_directory != current_page_directory) {
        paging_switch_directory(current_process->page_directory);
    }
    
    // Copy the data
    memcpy(user_buf, kernel_buf, size);
    
    // Switch back
    if (saved_dir != current_page_directory) {
        paging_switch_directory(saved_dir);
    }
    
    return 0;
}

// System call implementations

int sys_console_write(const char* str, size_t len) {
    printf("SYSCALL: sys_console_write called with len=%u, ptr=0x%x\n", len, (uint32_t)str);
    
    // Validate user pointer
    if (!is_valid_user_pointer(str, len)) {
        printf("SYSCALL: Invalid user pointer in sys_console_write\n");
        return -1; // EFAULT - Invalid address
    }
    
    // Create kernel buffer for the string
    static char kernel_buf[512];
    size_t copy_len = len;
    if (copy_len > sizeof(kernel_buf) - 1) {
        copy_len = sizeof(kernel_buf) - 1;
        printf("SYSCALL: Truncating output to %u bytes\n", copy_len);
    }
    
    // Copy from user space
    if (copy_from_user(kernel_buf, str, copy_len) != 0) {
        printf("SYSCALL: Failed to copy from user space\n");
        return -1;
    }
    
    kernel_buf[copy_len] = '\0'; // Null terminate for safety
    
    // Output to console with prefix
    printf("USER OUTPUT: ");
    for (size_t i = 0; i < copy_len; i++) {
        kputchar(kernel_buf[i]);
    }
    
    return copy_len;
}

int sys_console_read(char* buf, size_t len) {
    printf("SYSCALL: sys_console_read called with len=%u, ptr=0x%x\n", len, (uint32_t)buf);
    
    if (!is_valid_user_pointer(buf, len)) {
        printf("SYSCALL: Invalid user pointer in sys_console_read\n");
        return -1; // EFAULT - Invalid address
    }
    
    // Create kernel buffer for input
    static char kernel_buf[256];
    size_t max_len = len;
    if (max_len > sizeof(kernel_buf) - 1) {
        max_len = sizeof(kernel_buf) - 1;
    }
    
    // Simple implementation - read one line
    size_t i = 0;
    printf("Reading input from user...\n");
    
    while (i < max_len - 1) {
        keyboard_state_activate();
        while (keyboard_state.keyboard_input_on);
        
        char c;
        get_keyboard_buffer(&c);
        
        if (c == '\n' || c == '\r') {
            kernel_buf[i] = '\n';
            i++;
            break;
        } else if (c == '\b' && i > 0) {
            i--;
            handle_backspace();
        } else if (c >= 32 && c <= 126) { // Printable
            kernel_buf[i] = c;
            kputchar(c);
            i++;
        }
    }
    kernel_buf[i] = '\0';
    
    // Copy to user space
    if (copy_to_user(buf, kernel_buf, i + 1) != 0) {
        printf("SYSCALL: Failed to copy to user space\n");
        return -1;
    }
    
    return i;
}

int sys_get_key(void) {
    printf("SYSCALL: sys_get_key called\n");
    
    keyboard_state_activate();
    while (keyboard_state.keyboard_input_on);
    
    char c;
    get_keyboard_buffer(&c);
    printf("SYSCALL: sys_get_key returning '%c' (0x%02x)\n", c, (unsigned char)c);
    return c;
}

void sys_exit(int status) {
    printf("SYSCALL: sys_exit called with status %d\n", status);
    
    if (current_process) {
        printf("Process %d (%s) exited with status %d\n", 
               current_process->pid, current_process->name, status);
        current_process->exit_status = status;
        current_process->state = PROCESS_ZOMBIE;
        
        // TODO: Implement proper process cleanup
        // - Free user pages
        // - Close file descriptors  
        // - Notify parent process
        
        // Switch back to kernel process and page directory
        printf("Switching back to kernel process...\n");
        current_process = process_table[0]; // kernel process
        paging_switch_directory(kernel_page_directory);
        
        // Instead of infinite loop, return to allow kernel to continue
        printf("User process exited successfully, returning to kernel\n");
        return;
    } else {
        printf("sys_exit called with no current process!\n");
    }
    
    // Infinite loop to prevent returning to user space if no kernel process
    while(1) {
        __asm__ volatile("hlt");
    }
}

int sys_write(int fd, const void* buf, size_t count) {
    printf("SYSCALL: sys_write called with fd=%d, count=%u, ptr=0x%x\n", 
           fd, count, (uint32_t)buf);
    
    // For now, redirect stdout/stderr to console write
    if (fd == 1 || fd == 2) { // stdout or stderr
        return sys_console_write((const char*)buf, count);
    }
    
    printf("SYSCALL: Unsupported file descriptor %d\n", fd);
    return -1; // Unsupported file descriptor
}

int sys_read(int fd, void* buf, size_t count) {
    printf("SYSCALL: sys_read called with fd=%d, count=%u, ptr=0x%x\n", 
           fd, count, (uint32_t)buf);
    
    // For now, redirect stdin to console read
    if (fd == 0) { // stdin
        return sys_console_read((char*)buf, count);
    }
    
    printf("SYSCALL: Unsupported file descriptor %d\n", fd);
    return -1; // Unsupported file descriptor
}