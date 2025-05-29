global page_fault_handler_asm ; page fault handler
extern page_fault_handler
; Page fault handler
page_fault_handler_asm:
    ; Error code is already pushed by CPU
    push dword 0        ; Push dummy value for gs
    push dword 0        ; Push dummy value for fs
    push es
    push ds
    pusha              ; Push all general purpose registers
    
    ; Load kernel data segment
    mov ax, 0x10       ; Kernel data segment selector
    mov ds, ax
    mov es, ax
    
    ; Pass pointer to interrupt frame as parameter
    push esp
    call page_fault_handler
    add esp, 4
    
    ; Restore registers
    popa
    pop ds
    pop es
    add esp, 8         ; Skip fs and gs dummy values
    add esp, 4         ; Skip error code
    iret

section .note.GNU-stack
