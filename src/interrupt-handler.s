global keyboard_isr_asm  ; keyboard interrupt handler
extern keyboard_isr ; C keyboard handler

; Keyboard ISR
keyboard_isr_asm:
    pusha
    call keyboard_isr
    popa
    iret


extern timer_isr     ; C‐handler
global timer_isr_asm

; … setelah page_fault and syscall stubs …

; Timer (IRQ0) ISR
timer_isr_asm:
    pusha
    push ds
    push es
    push fs
    push gs

    ; masuk ke segmen data kernel
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    push esp               ; arg: pointer InterruptFrame
    call timer_isr
    add esp, 4

    pop gs
    pop fs
    pop es
    pop ds
    popa
    iret

section .note.GNU-stack
