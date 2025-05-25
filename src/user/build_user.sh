#!/bin/bash
# Build user-mode programs as flat binaries

# Compile user shell
gcc -m32 -ffreestanding -nostdlib -fno-pic -fno-pie \
    -O2 -c shell_user.c -o shell_user.o

# Link as flat binary starting at 0x08048000 (typical user space address)
ld -m elf_i386 -Ttext=0x08048000 --oformat binary \
   -o shell_user.bin shell_user.o

# Convert to C array for embedding in kernel
xxd -i shell_user.bin > shell_user_binary.h