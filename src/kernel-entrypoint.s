global loader       ; the entry symbol for ELF
global load_gdt     ; load GDT table
global keyboard_isr_asm  ; keyboard interrupt handler
global page_fault_handler_asm ; page fault handler
global syscall_entry ; system call handler
global syscall_handler_asm ; system call handler assembly wrapper
global timer_interrupt_handler_asm ; timer interrupt handler assembly wrapper

extern kernel_setup ; kernel
extern _gdt_gdtr
extern tss_init
extern paging_init
extern keyboard_isr ; C keyboard handler
extern page_fault_handler
extern syscall_handler
extern timer_interrupt_handler ; Timer interrupt handler

KERNEL_STACK_SIZE equ 4096           ; size of stack in bytes
MAGIC_NUMBER      equ 0x1BADB002     ; define the magic number constant
FLAGS             equ 0x0            ; multiboot flags
CHECKSUM          equ -MAGIC_NUMBER  ; calculate the checksum
                                     ; (magic number + checksum + flags should equal 0)

section .bss
align 4                              ; align at 4 bytes
kernel_stack:                        ; label points to beginning of memory
    resb KERNEL_STACK_SIZE           ; reserve stack for the kernel

section .multiboot                   ; GNU GRUB Multiboot header
align 4                              ; the code must be 4 byte aligned
    dd MAGIC_NUMBER                  ; write the magic number to the machine code,
    dd FLAGS                         ; the flags,
    dd CHECKSUM                      ; and the checksum


section .text                                  ; start of the text (code) 
loader:                                        ; the loader label (defined as entry point in linker script)
    mov  esp, kernel_stack + KERNEL_STACK_SIZE ; setup stack register to proper location
    ; ==== tahap 0  : pasang GDT & TSS ====
    push dword _gdt_gdtr
    call load_gdt           ; lgdt + far-jmp + segmen data
    add  esp, 4

    extern tss_init
    push dword (kernel_stack + KERNEL_STACK_SIZE)
    call tss_init           ; isi descriptor & ltr
    add  esp, 4

    ; ==== tahap 1 : inisialisasi paging (masih intr OFF) ====
    extern paging_init
    call paging_init

    ; ==== tahap 2 : lanjut booting kernel ====
    call kernel_setup
.loop:
    jmp .loop                                  ; loop forever

; Keyboard ISR
keyboard_isr_asm:
    pusha
    call keyboard_isr
    popa
    iret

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

; Timer interrupt handler (IRQ 0)
timer_interrupt_handler_asm:
    pusha              ; Save all general purpose registers
    push ds
    push es
    
    ; Load kernel data segment
    mov ax, 0x10       ; Kernel data segment selector
    mov ds, ax
    mov es, ax
    
    ; Call C handler
    call timer_interrupt_handler
    
    ; Restore registers
    pop es
    pop ds
    popa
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

; More details: https://en.wikibooks.org/wiki/X86_Assembly/Protected_Mode
load_gdt:
    cli
    mov  eax, [esp+4]
    lgdt [eax] ; Load GDT from GDTDescriptor, eax at this line will point GDTR location

    ; Set bit-0 (Protection Enable bit-flag) in Control Register 0 (CR0)
    ; This is optional, as usually GRUB already start with protected mode flag enabled
    mov  eax, cr0
    or   eax, 1
    mov  cr0, eax

    ; Far jump to update cs register
    ; Warning: Invalid GDT will raise exception in following instruction below
    jmp 0x8:flush_cs
flush_cs:
    mov ax, 10h ; Update all segment register
    mov ss, ax
    mov ds, ax
    mov es, ax
    ret

section .note.GNU-stack

