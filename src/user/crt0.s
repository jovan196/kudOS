.section .text
.global _start
.extern main

_start:
    pushl %ebp
    movl %esp, %ebp
    
    xorl %eax, %eax
    xorl %ebx, %ebx  
    xorl %ecx, %ecx
    xorl %edx, %edx
    
    call main
    
    movl %eax, %ebx
    
    movl $1, %eax
    int $0x80
    
    jmp _start_exit_loop

_start_exit_loop:
    hlt
    jmp _start_exit_loop

.global __start
__start:
    jmp _start