[global keyboard_isr_asm]
[extern keyboard_isr]

keyboard_isr_asm:
    pusha
    call keyboard_isr
    popa
    iret
