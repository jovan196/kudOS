#!/bin/bash
# Build user-mode programs as ELF binaries

# Compile user shell
gcc -m32 -ffreestanding -nostdlib -fno-pic -fno-pie \
    -O2 -c shell_user.c -o shell_user.o

# Link shell ELF binary starting at 0x08048000
ld -m elf_i386 -Ttext=0x08048000 \
   -o shell_user.elf shell_user.o

# Convert shell ELF to C header
xxd -i shell_user.elf > shell_user_binary.h
echo "Built ELF file: shell_user.elf"
echo "ELF binary embedded in: shell_user_binary.h"

### === Build clock user program ===

# Compile clock
gcc -m32 -ffreestanding -nostdlib -fno-pic -fno-pie \
    -O2 -c clock.c -o clock.o 

# Compile crt0.s (pastikan path benar!)
nasm -f elf32 crt0.s -o crt0.o -DSYMBOL_MAIN=main 

# Debug: cek symbol main
nm clock.o | grep main 

# Link as ELF with crt0
ld -m elf_i386 -Ttext=0x08048000 \
   -o clock_user.elf crt0.o clock.o 

# Convert ELF to C array
xxd -i clock_user.elf > clock_user_binary.h
echo "Built ELF file: clock_user.elf"
echo "ELF binary embedded in: clock_user_binary.h"
