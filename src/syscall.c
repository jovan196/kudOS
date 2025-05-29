#include "header/syscall.h"
#include "header/interrupt.h"
#include "header/cpu/idt.h"
#include "header/keyboard.h"
#include "header/kprintf.h"
#include "header/process.h"
#include "header/shell.h"
#include "header/fs_test.h"
#include "header/portio.h"
#include "header/scheduler.h"
#include "header/memory.h"
#include "header/filesystem/ext2.h"
#include <stddef.h>

extern void syscall_handler_asm(void);

#define CMOS_ADDRESS 0x70
#define CMOS_DATA    0x71
#define CMOS_SECONDS 0x00
#define CMOS_MINUTES 0x02
#define CMOS_HOURS   0x04
#define CMOS_DAY     0x07
#define CMOS_MONTH   0x08
#define CMOS_YEAR    0x09
typedef long time_t;
typedef long off_t;

static uint8_t bcd_to_binary(uint8_t bcd) {
    return ((bcd >> 4) * 10) + (bcd & 0x0F);
}

static uint8_t cmos_read(uint8_t reg) {
    out(CMOS_ADDRESS, reg);
    return in(CMOS_DATA);
}

static void cmos_get_time(cmos_time_t* time) {
    time->seconds = bcd_to_binary(cmos_read(CMOS_SECONDS));
    time->minutes = bcd_to_binary(cmos_read(CMOS_MINUTES));
    time->hours = bcd_to_binary(cmos_read(CMOS_HOURS));
    time->day = bcd_to_binary(cmos_read(CMOS_DAY));
    time->month = bcd_to_binary(cmos_read(CMOS_MONTH));
    time->year = bcd_to_binary(cmos_read(CMOS_YEAR));
}

void syscall_init(void) {
    set_interrupt_gate(0x80, syscall_handler_asm, 3);
    kprintf("System call interface initialized (INT 0x80)\n");
}

void syscall_handler(struct InterruptFrame* frame) {
    switch (frame->eax) {
        case SYS_EXIT:
            sys_exit(frame->ebx);
            break;
            
        case SYS_FORK:
            frame->eax = sys_fork();
            break;
            
        case SYS_READ:
            frame->eax = sys_read(frame->ebx, (void*)frame->ecx, frame->edx);
            break;
            
        case SYS_WRITE:
            frame->eax = sys_write(frame->ebx, (const void*)frame->ecx, frame->edx);
            break;
            
        case SYS_OPEN:
            frame->eax = sys_open((const char*)frame->ebx, frame->ecx);
            break;
            
        case SYS_CLOSE:
            frame->eax = sys_close(frame->ebx);
            break;
            
        case SYS_WAITPID:
            frame->eax = sys_waitpid(frame->ebx, (int*)frame->ecx, frame->edx);
            break;
            
        case SYS_CREAT:
            frame->eax = sys_creat((const char*)frame->ebx, frame->ecx);
            break;
            
        case SYS_UNLINK:
            frame->eax = sys_unlink((const char*)frame->ebx);
            break;
            
        case SYS_EXECVE:
            frame->eax = sys_execve((const char*)frame->ebx, (char**)frame->ecx, (char**)frame->edx);
            break;
            
        case SYS_CHDIR:
            frame->eax = sys_chdir((const char*)frame->ebx);
            break;
            
        case SYS_TIME:
            frame->eax = sys_time((time_t*)frame->ebx);
            break;
            
        case SYS_GETPID:
            frame->eax = sys_getpid();
            break;
            
        case SYS_KILL:
            frame->eax = sys_kill(frame->ebx);
            break;
            
        case SYS_MKDIR:
            frame->eax = sys_mkdir((const char*)frame->ebx, frame->ecx);
            break;
            
        case SYS_RMDIR:
            frame->eax = sys_rmdir((const char*)frame->ebx);
            break;
            
        case SYS_DUP:
            frame->eax = sys_dup(frame->ebx);
            break;
            
        case SYS_PIPE:
            frame->eax = sys_pipe((int*)frame->ebx);
            break;
            
        case SYS_BRK:
            frame->eax = (uint32_t)sys_brk((void*)frame->ebx);
            break;
            
        case SYS_GETUID:
            frame->eax = sys_getuid();
            break;
            
        case SYS_SETUID:
            frame->eax = sys_setuid(frame->ebx);
            break;
            
        case SYS_ALARM:
            frame->eax = sys_alarm(frame->ebx);
            break;
            
        case SYS_PAUSE:
            frame->eax = sys_pause();
            break;
            
        case SYS_ACCESS:
            frame->eax = sys_access((const char*)frame->ebx, frame->ecx);
            break;
            
        case SYS_SYNC:
            frame->eax = sys_sync();
            break;
            
        case SYS_MMAP: {
            // Extract parameters from interrupt frame
            void* addr = (void*)frame->ebx;
            size_t length = frame->ecx;
            int prot = frame->edx;
            int flags = frame->esi;
            int fd = frame->edi;
            off_t offset = 0; // For now, always 0
            
            frame->eax = (uint32_t)sys_mmap(addr, length, prot, flags, fd, offset);
            break;
        }
            
        case SYS_MUNMAP:
            frame->eax = sys_munmap((void*)frame->ebx, frame->ecx);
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
            
        case SYS_CLEAR_SCREEN:
            frame->eax = sys_clear_screen();
            break;
            
        case SYS_USER_EDITOR:
            frame->eax = sys_user_editor();
            break;
            
        case SYS_FS_TEST_WRITE:
            frame->eax = sys_fs_test_write((const void*)frame->ebx, frame->ecx);
            break;
            
        case SYS_FS_TEST_READ:
            frame->eax = sys_fs_test_read((const void*)frame->ebx);
            break;
            
        case SYS_FS_TEST_DELETE:
            frame->eax = sys_fs_test_delete((const void*)frame->ebx);
            break;
            
        case SYS_EXEC:
            frame->eax = sys_exec((const char*)frame->ebx);
            break;
            
        case SYS_PS:
            frame->eax = sys_ps((process_info_t*)frame->ebx, frame->ecx);
            break;
            
        case SYS_GET_TIME:
            frame->eax = sys_get_time((cmos_time_t*)frame->ebx);
            break;
            
        default:
            kprintf("Unknown system call: %d\n", frame->eax);
            frame->eax = -1;
            break;
    }
}

static bool is_valid_user_pointer(const void* ptr, size_t size) {
    uint32_t addr = (uint32_t)ptr;
    uint32_t end_addr = addr + size;
    
    if (end_addr < addr) return false;
    
    if (addr < 0x08048000 || end_addr >= 0xC0000000) {
        return false;
    }
    
    return true;
}

static bool is_user_cstr(const char *s) {
    if (!is_valid_user_pointer(s, 1)) return false;
    for (int i = 0; i < 256; i++) {
        if (!is_valid_user_pointer(s + i, 1)) return false;
        if (s[i] == '\0') return true;
    }
    return false;
}

int sys_console_write(const char* str, size_t len) {
    if (!is_valid_user_pointer(str, len)) {
        return -1;
    }
    
    for (size_t i = 0; i < len; i++) {
        kputchar(str[i]);
    }
    return len;
}

int sys_console_read(char* buf, size_t len) {
    if (!is_valid_user_pointer(buf, len)) {
        return -1;
    }
    
    size_t i = 0;
    while (i < len - 1) {
        keyboard_state_activate();
        while (keyboard_state.keyboard_input_on) {
            __asm__ volatile("sti; hlt; cli");
        }
        
        char c;
        get_keyboard_buffer(&c);
        
        if (c == '\n' || c == '\r') {
            kputchar('\n');
            buf[i] = '\n';
            i++;
            break;
        } else if (c == '\b' && i > 0) {
            i--;
            handle_backspace();
        } else if (c >= 32 && c <= 126) {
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
    while (keyboard_state.keyboard_input_on) {
        __asm__ volatile("sti; hlt; cli");
    }
    
    char c;
    get_keyboard_buffer(&c);
    return c;
}

void sys_exit(int status) {
    if (current_process) {
        kprintf("Process %d (%s) exited with status %d\n", 
               current_process->pid, current_process->name, status);
        current_process->exit_status = status;
        current_process->state = PROCESS_TERMINATED;
        
        scheduler_switch_to_next_process();
    } else {
        kprintf("sys_exit called with no current process!\n");
    }
    
    while(1) {
        __asm__ volatile("hlt");
    }
}

int sys_write(int fd, const void* buf, size_t count) {
    if (fd == 1 || fd == 2) {
        return sys_console_write(buf, count);
    }
    return -1;
}

int sys_read(int fd, void* buf, size_t count) {
    if (fd == 0) {
        return sys_console_read(buf, count);
    }
    return -1;
}

int sys_clear_screen(void) {
    clear_display();
    return 0;
}

int sys_user_editor(void) {
    __asm__ volatile("sti");
    shell_editor();
    __asm__ volatile("cli");
    return 0;
}

int sys_fs_test_write(const char *name, size_t size) {
    if (!is_user_cstr(name)) return -1;
    fs_test_write(name, size);  // This should only have 2 parameters
    return 0;
}

// 2. If it's fs_test_read - fix the parameter count  
int sys_fs_test_read(const char *name) {
    if (!is_user_cstr(name)) return -1;
    fs_test_read(name);  // This should only have 1 parameter
    return 0;
}

// 3. If it's fs_test_delete - fix the parameter count
int sys_fs_test_delete(const char *name) {
    if (!is_user_cstr(name)) return -1;
    fs_test_delete(name, false);  // Non-recursive delete
    return 0;
}

int sys_exec(const char* program_name) {
    if (!is_user_cstr(program_name)) return -1;
    
    kprintf("Executing program: %s\n", program_name);
    
    process_t* new_proc = process_create(program_name);
    if (!new_proc) {
        return -1;
    }
    
    new_proc->state = PROCESS_READY;
    
    return new_proc->pid;
}

int sys_kill(int pid) {
    if (pid <= 0) return -1;
    
    for (int i = 0; i < MAX_PROCESSES; i++) {
        if (process_table[i] && (int)process_table[i]->pid == pid) {  // Cast to int
            if (pid == 0) {
                return -1;
            }
            
            process_table[i]->state = PROCESS_TERMINATED;
            kprintf("Process %d terminated\n", pid);
            return 0;
        }
    }
    
    return -1;
}

int sys_ps(process_info_t* info_array, int max_count) {
    if (!is_valid_user_pointer(info_array, sizeof(process_info_t) * max_count)) {
        return -1;
    }
    
    int count = 0;
    
    for (int i = 0; i < MAX_PROCESSES && count < max_count; i++) {
        if (process_table[i]) {
            info_array[count].pid = process_table[i]->pid;
            info_array[count].state = process_table[i]->state;
            
            for (int j = 0; j < 31; j++) {
                info_array[count].name[j] = process_table[i]->name[j];
                if (process_table[i]->name[j] == '\0') break;
            }
            info_array[count].name[31] = '\0';
            
            count++;
        }
    }
    
    return count;
}

int sys_get_time(cmos_time_t* time) {
    if (!is_valid_user_pointer(time, sizeof(cmos_time_t))) {
        return -1;
    }
    
    cmos_get_time(time);
    return 0;
}

int sys_getpid(void) {
    if (current_process) {
        return current_process->pid;
    }
    return -1;
}

int sys_fork(void) {
    if (!current_process) return -1;
    
    process_t* child = process_create("child");
    if (!child) return -1;
    
    child->parent_pid = current_process->pid;
    child->state = PROCESS_READY;
    
    return child->pid;
}

int sys_waitpid(int pid, int* status, int options) {
    (void)options;
    
    if (!is_valid_user_pointer(status, sizeof(int))) {
        return -1;
    }
    
    for (int i = 0; i < MAX_PROCESSES; i++) {
        if (process_table[i] && (int)process_table[i]->pid == pid) {  // Cast to int
            while (process_table[i]->state != PROCESS_TERMINATED) {
                scheduler_switch_to_next_process();
            }
            
            *status = process_table[i]->exit_status;
            return pid;
        }
    }
    
    return -1;
}

int sys_open(const char* pathname, int flags) {
    (void)flags;
    if (!is_user_cstr(pathname)) return -1;
    
    return -1;
}

int sys_close(int fd) {
    (void)fd;
    return -1;
}

int sys_creat(const char* pathname, int mode) {
    (void)mode;
    if (!is_user_cstr(pathname)) return -1;
    
    return -1;
}

int sys_unlink(const char* pathname) {
    if (!is_user_cstr(pathname)) return -1;
    
    return -1;
}

int sys_execve(const char* filename, char* const argv[], char* const envp[]) {
    (void)argv;
    (void)envp;
    if (!is_user_cstr(filename)) return -1;
    
    return sys_exec(filename);
}

int sys_chdir(const char* path) {
    if (!is_user_cstr(path)) return -1;
    
    return 0;
}

int sys_time(time_t* tloc) {
    if (tloc && !is_valid_user_pointer(tloc, sizeof(time_t))) {
        return -1;
    }
    
    // Simple implementation - return current seconds since boot
    static time_t boot_time = 0;
    boot_time++;
    
    if (tloc) {
        *tloc = boot_time;
    }
    
    return boot_time;
}

int sys_mkdir(const char* pathname, int mode) {
    (void)mode;
    if (!is_user_cstr(pathname)) return -1;
    
    return -1;
}

int sys_rmdir(const char* pathname) {
    if (!is_user_cstr(pathname)) return -1;
    
    return -1;
}

int sys_dup(int oldfd) {
    (void)oldfd;
    return -1;
}

int sys_pipe(int pipefd[2]) {
    if (!is_valid_user_pointer(pipefd, sizeof(int) * 2)) {
        return -1;
    }
    
    return -1;
}

void* sys_brk(void* addr) {
    (void)addr;
    return (void*)-1;
}

int sys_getuid(void) {
    return 0;
}

int sys_setuid(int uid) {
    (void)uid;
    return 0;
}

int sys_alarm(unsigned int seconds) {
    (void)seconds;
    return 0;
}

int sys_pause(void) {
    while (1) {
        __asm__ volatile("hlt");
    }
    return 0;
}

int sys_access(const char* pathname, int mode) {
    (void)mode;
    if (!is_user_cstr(pathname)) return -1;
    
    return 0;
}

int sys_sync(void) {
    return 0;
}

void* sys_mmap(void* addr, size_t length, int prot, int flags, int fd, off_t offset) {
    (void)addr;
    (void)length;
    (void)prot;
    (void)flags;
    (void)fd;
    (void)offset;
    
    return (void*)-1;
}

int sys_munmap(void* addr, size_t length) {
    (void)addr;
    (void)length;
    return -1;
}

void syscall_exit(int status) {
    kprintf("Process %d exiting with status %d\n", current_process->pid, status);
    
    current_process->state = PROCESS_TERMINATED;
    
    scheduler_switch_to_next_process();
    
    while(1) __asm__ volatile("hlt");
}

