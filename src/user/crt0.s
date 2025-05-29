global _start
extern main

section .text
_start:
    call main
    mov ebx, eax
    mov eax, 10       ; syscall number for exit
    int 0x30