global loader       ; the entry symbol for ELF
global load_gdt     ; load GDT table
global keyboard_isr_asm  ; keyboard interrupt handler
extern kernel_setup ; kernel
extern keyboard_isr ; C keyboard handler
extern _paging_kernel_page_directory ; Defined in paging.c
extern _linker_kernel_stack_top    ; Defined in linker.ld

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


section .text
align 4

global loader
loader:
    cli                         ; disable interrupts
    call load_gdt               ; muat GDT

    ; 1) Set CR3 ke physical address page-directory
    mov   eax, _paging_kernel_page_directory
    mov   cr3, eax

    ; 2) Enable PSE (4 MiB pages) di CR4
    mov   eax, cr4
    or    eax, 0x10             ; bit4 = PSE
    mov   cr4, eax

    ; 3) Enable paging (PG) di CR0
    mov   eax, cr0
    or    eax, 0x80000000       ; bit31 = PG
    mov   cr0, eax
    
    ; setelah ini semua fetch instruksi sudah pakai virtual address

    jmp   loader2               ; lompat ke kode di virtual space

loader2:
    ; 4) Hapus identity‐map PDE[0] (boot stage only)
    mov   eax, _paging_kernel_page_directory
    mov   dword [eax], 0

    ; 5) Inisialisasi stack (virtual)
    mov   esp, _linker_kernel_stack_top
    mov   ebp, esp

    ; 6) Panggil C entrypoint
    call  kernel_setup

    hlt                         ; seharusnya tidak kembali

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

