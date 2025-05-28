global loader
global load_gdt
global keyboard_isr_asm
global page_fault_handler_asm
global syscall_handler_asm
global timer_interrupt_handler_asm

extern kernel_setup
extern _gdt_gdtr
extern tss_init
extern paging_init
extern clean_keyboard_isr ; Clean keyboard handler
extern page_fault_handler
extern syscall_handler
extern timer_interrupt_handler

KERNEL_STACK_SIZE equ 4096
MAGIC_NUMBER      equ 0x1BADB002
FLAGS             equ 0x0
CHECKSUM          equ -MAGIC_NUMBER

section .bss
align 4
kernel_stack:
    resb KERNEL_STACK_SIZE

section .multiboot
align 4
    dd MAGIC_NUMBER
    dd FLAGS
    dd CHECKSUM

section .text
loader:
    mov  esp, kernel_stack + KERNEL_STACK_SIZE
    
    ; Initialize GDT & TSS
    push dword _gdt_gdtr
    call load_gdt
    add  esp, 4

    extern tss_init
    push dword (kernel_stack + KERNEL_STACK_SIZE)
    call tss_init
    add  esp, 4

    ; Initialize paging
    extern paging_init
    call paging_init

    ; Start kernel
    call kernel_setup
.loop:
    jmp .loop

; Clean keyboard ISR (no debug spam)
keyboard_isr_asm:
    pusha
    push ds
    push es
    
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    
    call clean_keyboard_isr
    
    pop es
    pop ds
    popa
    iret

; Page fault handler
page_fault_handler_asm:
    pusha
    push ds
    push es
    push fs
    push gs
    
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    
    push esp
    call page_fault_handler
    add esp, 4
    
    pop gs
    pop fs
    pop es
    pop ds
    popa
    
    add esp, 4
    iret

; System call handler
syscall_handler_asm:
    pusha
    push ds
    push es
    push fs
    push gs
    
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    
    push edx
    push ecx
    push ebx
    push eax
    
    call syscall_handler
    
    add esp, 16
    
    pop gs
    pop fs
    pop es
    pop ds
    
    mov [esp + 28], eax
    popa
    
    iret

; Timer interrupt handler
timer_interrupt_handler_asm:
    pusha
    push ds
    push es
    push fs
    push gs
    
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax
    
    call timer_interrupt_handler
    
    mov al, 0x20
    out 0x20, al
    
    pop gs
    pop fs
    pop es
    pop ds
    popa
    
    iret

load_gdt:
    cli
    mov  eax, [esp+4]
    lgdt [eax]

    mov  eax, cr0
    or   eax, 1
    mov  cr0, eax

    jmp 0x8:flush_cs
flush_cs:
    mov ax, 10h
    mov ss, ax
    mov ds, ax
    mov es, ax
    ret

section .note.GNU-stack