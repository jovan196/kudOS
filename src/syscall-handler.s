global syscall_entry ; system call handler
global syscall_handler_asm ; system call handler assembly wrapper
extern syscall_handler
; System call handler (INT 0x80)
syscall_handler_asm:
    ; Save user context - match InterruptFrame structure
    push dword 0       ; Push dummy error code
    push dword 0x80    ; Push interrupt number
    push ds
    push es  
    push fs
    push gs
    pusha             ; Push all general purpose registers (edi,esi,ebp,esp,ebx,edx,ecx,eax)
    
    ; Load kernel segments
    mov ax, 0x10      ; Kernel data segment
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    
    ; Call C handler
    push esp          ; Pass pointer to InterruptFrame
    call syscall_handler
    add esp, 4
    
    ; Restore user context
    popa
    pop gs
    pop fs
    pop es
    pop ds
    add esp, 8        ; Skip int_number and error_code
    iret

syscall_entry:
    ; Save user context
    push dword 0       ; Push dummy error code for consistency
    push dword 0       ; Push dummy value for gs
    push dword 0       ; Push dummy value for fs
    push es
    push ds
    pusha             ; Push all general purpose registers
    
    ; Load kernel segments
    mov ax, 0x10      ; Kernel data segment
    mov ds, ax
    mov es, ax
    
    ; Call C handler
    push esp          ; Pass pointer to saved registers
    call syscall_handler
    add esp, 4
    
    ; Restore user context
    popa
    pop ds
    pop es
    add esp, 8        ; Skip fs and gs dummy values
    add esp, 4        ; Skip dummy error code
    iret

section .note.GNU-stack
