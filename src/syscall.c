#include "header/syscall.h"
#include "header/interrupt.h"
#include "header/cpu/idt.h"
#include "header/keyboard.h"
#include "header/kprintf.h"
#include <stddef.h>

extern void syscall_entry(void);
extern void syscall_handler_asm(void);

// Assembly entry for syscall handler
__asm__(
    ".global syscall_handler_asm\n"
    "syscall_handler_asm:\n"
    "pushal\n"
    "pushl %ds\n"
    "pushl %es\n"
    "mov $0x10, %ax\n"
    "mov %ax, %ds\n"
    "mov %ax, %es\n"
    "pushl %esp\n"
    "call syscall_handler\n"
    "add $4, %esp\n"
    "popl %es\n"
    "popl %ds\n"
    "popal\n"
    "iret\n"
);

void syscall_init(void) {
    // Set up INT 0x80 for system calls
    set_interrupt_gate(0x80, syscall_handler_asm, 3); // DPL=3 for user access
    printf("System call interface initialized (INT 0x80)\n");
}

void syscall_handler(struct InterruptFrame* frame) {
    // System call number in EAX
    // Arguments in EBX, ECX, EDX, ESI, EDI
    // Return value goes in EAX
    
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
            
        default:
            printf("Unknown system call: %d\n", frame->eax);
            frame->eax = -1;
            break;
    }
}

// System call implementations
int sys_console_write(const char* str, size_t len) {
    // Validate user pointer (check if in user space)
    if ((uint32_t)str >= 0xC0000000) {
        return -1; // Invalid pointer
    }
    
    for (size_t i = 0; i < len; i++) {
        kputchar(str[i]);
    }
    return len;
}

int sys_console_read(char* buf, size_t len) {
    if ((uint32_t)buf >= 0xC0000000) {
        return -1;
    }
    
    // Simple implementation - read one line
    size_t i = 0;
    while (i < len - 1) {
        keyboard_state_activate();
        while (keyboard_state.keyboard_input_on);
        
        char c;
        get_keyboard_buffer(&c);
        
        if (c == '\n' || c == '\r') {
            buf[i] = '\n';
            i++;
            break;
        } else if (c == '\b' && i > 0) {
            i--;
            handle_backspace();
        } else if (c >= 32 && c <= 126) { // Printable
            buf[i] = c;
            kputchar(c);
            i++;
        }
    }
    buf[i] = '\0';
    return i;
}

int sys_get_key(void) {
    keyboard_state_activate();
    while (keyboard_state.keyboard_input_on);
    
    char c;
    get_keyboard_buffer(&c);
    return c;
}

void sys_exit(int status) {
    printf("Process exited with status %d\n", status);
    // TODO: Implement process termination
    while(1); // Halt for now
}

int sys_write(int fd, const void* buf, size_t count) {
    (void)fd;
    return sys_console_write(buf, count);
}

int sys_read(int fd, void* buf, size_t count) {
    (void)fd;
    return sys_console_read(buf, count);
}