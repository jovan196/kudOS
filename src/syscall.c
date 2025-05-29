#include "header/syscall.h"
#include "header/interrupt.h"
#include "header/cpu/idt.h"
#include "header/keyboard.h"
#include "header/kprintf.h"
#include "header/process.h"
#include "header/shell.h" // Buat buka text editor dari kernel shell
#include "header/fs_test.h"
#include "header/filesystem/ext2.h"
#include "header/process.h" // Buat fs_test (porting dari kernel shell ke user shell)
#include <stddef.h>

extern void syscall_handler_asm(void);

void syscall_init(void)
{
    // Set up INT 0x80 for system calls
    set_interrupt_gate(0x80, syscall_handler_asm, 3); // DPL=3 for user access
    kprintf("System call interface initialized (INT 0x80)\n");
}

void syscall_handler(struct InterruptFrame *frame)
{
    // System call number in EAX
    // Arguments in EBX, ECX, EDX, ESI, EDI
    // Return value goes in EAX

    switch (frame->eax)
    {
    case SYS_EXIT:
        sys_exit(frame->ebx);
        break;

    case SYS_WRITE:
        frame->eax = sys_write(frame->ebx, (const void *)frame->ecx, frame->edx);
        break;

    case SYS_READ:
        frame->eax = sys_read(frame->ebx, (void *)frame->ecx, frame->edx);
        break;

    case SYS_CONSOLE_WRITE:
        frame->eax = sys_console_write((const char *)frame->ebx, frame->ecx);
        break;

    case SYS_CONSOLE_READ:
        frame->eax = sys_console_read((char *)frame->ebx, frame->ecx);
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
        frame->eax = sys_fs_test_write((const void *)frame->ebx, frame->ecx);
        break;
    case SYS_FS_TEST_READ:
        frame->eax = sys_fs_test_read((const void *)frame->ebx);
        break;
    case SYS_FS_TEST_DELETE:
        frame->eax = sys_fs_test_delete((const void *)frame->ebx);
        break;
    case SYS_EXEC:
        sys_exec((char *)frame->ebx);
        break;

    default:
        kprintf("Unknown system call: %d\n", frame->eax);
        frame->eax = -1;
        break;
    }
}

// User space address validation
static bool is_valid_user_pointer(const void *ptr, size_t size)
{
    uint32_t addr = (uint32_t)ptr;
    uint32_t end_addr = addr + size;

    // Check for overflow
    if (end_addr < addr)
        return false;

    // User space should be below kernel space (0xC0000000)
    // and above minimum user address (0x08048000)
    if (addr < 0x08048000 || end_addr >= 0xC0000000)
    {
        return false;
    }

    return true;
}

// System call implementations
int sys_console_write(const char *str, size_t len)
{
    // Validate user pointer
    if (!is_valid_user_pointer(str, len))
    {
        return -1; // EFAULT - Invalid address
    }

    for (size_t i = 0; i < len; i++)
    {
        kputchar(str[i]);
    }
    return len;
}

int sys_console_read(char *buf, size_t len)
{
    if (!is_valid_user_pointer(buf, len))
    {
        return -1; // EFAULT - Invalid address
    }

    // Simple implementation - read one line
    size_t i = 0;
    while (i < len - 1)
    {
        keyboard_state_activate();
        while (keyboard_state.keyboard_input_on)
        {
            __asm__ volatile("sti; hlt; cli");
        }

        char c;
        get_keyboard_buffer(&c);

        if (c == '\n' || c == '\r')
        {
            kputchar('\n');
            buf[i] = '\n';
            i++;
            break;
        }
        else if (c == '\b' && i > 0)
        {
            i--;
            handle_backspace();
        }
        else if (c >= 32 && c <= 126)
        { // Printable
            buf[i] = c;
            kputchar(c);
            i++;
        }
    }
    buf[i] = '\0';
    return i;
}

int sys_get_key(void)
{
    keyboard_state_activate();
    while (keyboard_state.keyboard_input_on)
    {
        __asm__ volatile("sti; hlt; cli");
    }

    char c;
    get_keyboard_buffer(&c);
    return c;
}

void sys_exit(int status)
{
    if (current_process)
    {
        kprintf("Process %d (%s) exited with status %d\n",
                current_process->pid, current_process->name, status);
        current_process->exit_status = status;
        current_process->state = PROCESS_ZOMBIE;

        // TODO: Implement proper process cleanup
        // - Free user pages
        // - Close file descriptors
        // - Notify parent process

        // For now, just switch back to kernel
        // In a real OS, we'd schedule another process
        kprintf("Returning to kernel...\n");
    }
    else
    {
        kprintf("sys_exit called with no current process!\n");
    }

    // Infinite loop to prevent returning to user space
    while (1)
    {
        __asm__ volatile("hlt");
    }
}

int sys_write(int fd, const void *buf, size_t count)
{
    (void)fd;
    return sys_console_write(buf, count);
}

int sys_read(int fd, void *buf, size_t count)
{
    (void)fd;
    return sys_console_read(buf, count);
}

// Bersihkan layar VGA
int sys_clear_screen(void)
{
    clear_display(); // dari kprintf.c
    return 0;
}

// Panggil editor sederhana di kernel
int sys_user_editor(void)
{
    __asm__ volatile("sti"); // Buat re-enable IRQ delivery
    shell_editor();          // fungsi dari shell.c
    __asm__ volatile("cli"); // Buat disable IRQ sebelum return ke syscall handler
    return 0;
}

static bool is_user_cstr(const char *s)
{
    // pastikan pointer valid & null‐terminated
    if (!is_valid_user_pointer(s, 1))
        return false;
    // limit scan hingga, misal, 256 karakter
    for (int i = 0; i < 256; i++)
    {
        if (!is_valid_user_pointer(s + i, 1))
            return false;
        if (s[i] == '\0')
            return true;
    }
    return false;
}

int sys_fs_test_write(const char *name, size_t size)
{
    if (!is_user_cstr(name))
        return -1;
    fs_test_write(name, size);
    return 0;
}

int sys_fs_test_read(const char *name)
{
    if (!is_user_cstr(name))
        return -1;
    fs_test_read(name);
    return 0;
}

int sys_fs_test_delete(const char *name)
{
    if (!is_user_cstr(name))
        return -1;
    fs_test_delete(name, false);
    return 0;
}

void sys_exec(char *filename)
{
    struct EXT2DriverRequest req = {
        .buf = (uint8_t *)0,
        .name = filename,
        .name_len = strlen(filename),
        .parent_inode = 0, // gunakan root inode
        .buffer_size = 0x100000,
        .is_directory = false // karena ini file ELF
    };
    process_create_user_process(req);
}
