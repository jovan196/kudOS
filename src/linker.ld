ENTRY(loader)
OUTPUT_FORMAT(elf32-i386)
OUTPUT_ARCH(i386)

SECTIONS {
    . = 0xC0100000;
    _linker_kernel_virtual_addr_start  = .;
    _linker_kernel_physical_addr_start = . - 0xC0000000;

    .multiboot ALIGN(0x1000) : AT(ADDR(.multiboot)-0xC0000000) {
        KEEP(*(.multiboot))
    }

    .setup.text ALIGN(0x1000) : AT(ADDR(.setup.text)-0xC0000000) {
        *(.setup.text)
    }

    .text ALIGN(0x1000) : AT(ADDR(.text)-0xC0000000) {
        *(.text)
    }

    .rodata ALIGN(0x1000) : AT(ADDR(.rodata)-0xC0000000) {
        *(.rodata*)
    }

    .data ALIGN(0x1000) : AT(ADDR(.data)-0xC0000000) {
        *(.data)
    }

    .bss ALIGN(0x1000) : AT(ADDR(.bss)-0xC0000000) {
        *(COMMON)                        /* Place common symbols first */
        *kernel_entry.o(.bss)           /* Explicitly include .bss from kernel_entry.o
                                           This defines 'kernel_stack' and reserves its space. */
        *(EXCLUDE_FILE(*kernel_entry.o) .bss) /* Place .bss from all other object files */
        *(EXCLUDE_FILE(*kernel_entry.o) *bss) /* Catch any other bss sections, excluding kernel_entry.o */


        /* Now, the symbol 'kernel_stack' (from kernel_entry.o .bss) should be defined */
        _linker_kernel_stack_top = kernel_stack + 4096;
    }

    _linker_kernel_virtual_addr_end  = .;
    _linker_kernel_physical_addr_end = . - 0xC0000000;
}