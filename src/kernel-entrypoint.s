global loader       ; the entry symbol for ELF
global load_gdt     ; load GDT table
global keyboard_isr_asm  ; keyboard interrupt handler
global _paging_kernel_page_directory  ; export page directory
extern kernel_setup ; kernel
extern keyboard_isr ; C keyboard handler

KERNEL_STACK_SIZE equ 4096           ; size of stack in bytes
MAGIC_NUMBER      equ 0x1BADB002     ; define the magic number constant
FLAGS             equ 0x0            ; multiboot flags
CHECKSUM          equ -MAGIC_NUMBER  ; calculate the checksum
                                     ; (magic number + checksum + flags should equal 0)

; Higher half kernel constants
KERNEL_VIRTUAL_BASE equ 0xC0000000                  ; 3GB
KERNEL_PAGE_NUMBER equ (KERNEL_VIRTUAL_BASE >> 22)  ; Page directory index of kernel's 4MB PTE

section .multiboot                   ; GNU GRUB Multiboot header
align 4                              ; the code must be 4 byte aligned
    dd MAGIC_NUMBER                  ; write the magic number to the machine code,
    dd FLAGS                         ; the flags,
    dd CHECKSUM                      ; and the checksum

section .setup.text
align 0x1000
; Page directory: 1024 entries, each 4 bytes = 4KB total
_paging_kernel_page_directory:
    ; Identity map first 4MB (0x00000000 to 0x003FFFFF -> 0x00000000 to 0x003FFFFF)
    ; This is needed during the transition to higher half
    dd 0x00000083    ; Page 0: 4MB page, present, writable, supervisor
    times (KERNEL_PAGE_NUMBER - 1) dd 0  ; Pages 1 to 767 (before kernel) not present
    ; Map kernel to higher half (0xC0000000 to 0xC03FFFFF -> 0x00000000 to 0x003FFFFF)
    dd 0x00000083    ; Page 768 (3GB): 4MB page, present, writable, supervisor
    times (1024 - KERNEL_PAGE_NUMBER - 1) dd 0  ; Pages 769 to 1023 not present

section .bss
align 4                              ; align at 4 bytes
kernel_stack:                        ; label points to beginning of memory
    resb KERNEL_STACK_SIZE           ; reserve stack for the kernel

section .text                                  ; start of the text (code) 
loader:                                        ; the loader label (defined as entry point in linker script)    
    ; Install page directory
    mov eax, _paging_kernel_page_directory - KERNEL_VIRTUAL_BASE  ; Physical address
    mov cr3, eax
    
    ; Enable 4MB pages (PSE bit in CR4)
    mov eax, cr4
    or eax, 0x00000010    ; Set PSE bit (bit 4)
    mov cr4, eax
    
    ; Enable paging (PG bit in CR0)
    mov eax, cr0
    or eax, 0x80000000    ; Set PG bit (bit 31)
    mov cr0, eax
    
    ; Now paging is enabled. Jump to higher half kernel
    lea eax, [higher_half_start]
    jmp eax

higher_half_start:
    ; Remove identity mapping for first 4MB to free up virtual memory
    mov dword [_paging_kernel_page_directory], 0
    
    ; Reload page directory to flush TLB
    mov eax, cr3
    mov cr3, eax
    
    ; Set up the stack in higher half
    mov esp, kernel_stack + KERNEL_STACK_SIZE
    
    ; Reset EFLAGS
    push 0
    popf
    
    ; Call kernel setup
    call kernel_setup

.loop:
    jmp .loop

; Keyboard ISR
keyboard_isr_asm:
    pusha
    call keyboard_isr
    popa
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