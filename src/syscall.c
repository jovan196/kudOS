#include "header/syscall.h"
#include "header/keyboard.h"
#include "header/framebuffer.h"
#include "header/filesystem/ext2.h"
#include "header/interrupt.h"
#include <stdint.h>

void syscall_dispatcher(struct InterruptFrame *f) {
    uint32_t num = f->eax;
    switch (num) {
        case SYS_WRITE:
            f->eax = sys_write(f->ebx, (void*)f->ecx, f->edx);
            break;
        case SYS_READ:
            f->eax = sys_read(f->ebx, (void*)f->ecx, f->edx);
            break;
        case SYS_OPEN:
            f->eax = sys_open((const char*)f->ebx, f->ecx);
            break;
        case SYS_CLOSE:
            f->eax = sys_close(f->ebx);
            break;
        case SYS_EXEC:
            // Argv ada di [esi], agar simplenya: only NULL-terminated list
            f->eax = sys_exec((const char*)f->ebx, (char* const*)f->esi);
            break;
        case SYS_EXIT:
            sys_exit((int)f->ebx);
            break;
        default:
            f->eax = -1;
    }
}
