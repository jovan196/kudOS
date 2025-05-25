# System call entry point
.global syscall_entry
.type syscall_entry, @function

syscall_entry:
    # Save user context
    pushl %ds
    pushl %es
    pushl %fs
    pushl %gs
    pushal
    
    # Load kernel segments
    movw $0x10, %ax    # Kernel data segment
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs
    
    # Call C handler
    pushl %esp         # Pass pointer to saved registers
    call syscall_handler
    addl $4, %esp
    
    # Restore user context
    popal
    popl %gs
    popl %fs
    popl %es
    popl %ds
    
    iret

# Page fault handler entry
.global page_fault_handler_asm
.type page_fault_handler_asm, @function

page_fault_handler_asm:
    pushl %ds
    pushl %es
    pushl %fs
    pushl %gs
    pushal
    
    movw $0x10, %ax
    movw %ax, %ds
    movw %ax, %es
    movw %ax, %fs
    movw %ax, %gs
    
    pushl %esp
    call page_fault_handler
    addl $4, %esp
    
    popal
    popl %gs
    popl %fs
    popl %es
    popl %ds
    
    addl $4, %esp  # Skip error code
    iret