#!/bin/bash
# Build user-mode programs as ELF binaries

# Compile user shell and utilities
gcc -m32 -ffreestanding -nostdlib -fno-pic -fno-pie \
    -O2 -c shell_user.c -o shell_user.o

gcc -m32 -ffreestanding -nostdlib -fno-pic -fno-pie \
    -O2 -c user_syscalls.c -o user_syscalls.o

gcc -m32 -ffreestanding -nostdlib -fno-pic -fno-pie \
    -O2 -c user_utils.c -o user_utils.o

# Link as ELF binary starting at 0x08048000 (typical user space address)
ld -m elf_i386 -Ttext=0x08048000 \
   -o shell_user.elf shell_user.o user_syscalls.o user_utils.o

# Convert ELF directly to C array for embedding in kernel
xxd -i shell_user.elf > shell_user_binary.h

echo "Built ELF file: shell_user.elf"
echo "ELF binary embedded in: shell_user_binary.h"