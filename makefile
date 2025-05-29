# Compiler & Linker
ASM           = nasm
CC            = gcc
LD            = ld

# Directories
SOURCE_FOLDER = src
OUTPUT_FOLDER = bin
ISO_NAME      = OS2025

# Userspace Shell Directories
USER_DIR        := src/user
USER_BUILD_SH   := $(USER_DIR)/build_user.sh

# Compiler Flags
WARNING_CFLAG = -Wall -Wextra -Werror
DEBUG_CFLAG   = -fshort-wchar -g
STRIP_CFLAG   = -nostdlib -fno-stack-protector -nostartfiles -nodefaultlibs -ffreestanding
CFLAGS        = $(DEBUG_CFLAG) $(WARNING_CFLAG) $(STRIP_CFLAG) -m32 -c -I$(SOURCE_FOLDER)
AFLAGS        = -f elf32 -g -F dwarf
LFLAGS        = -T $(SOURCE_FOLDER)/linker.ld -melf_i386

DISK_NAME	  = storage

# Object files
OBJ = \
	$(OUTPUT_FOLDER)/kernel_entry.o \
	$(OUTPUT_FOLDER)/kernel.o \
	$(OUTPUT_FOLDER)/framebuffer.o \
	$(OUTPUT_FOLDER)/portio.o \
	$(OUTPUT_FOLDER)/idt.o \
	$(OUTPUT_FOLDER)/interrupt.o \
	$(OUTPUT_FOLDER)/keyboard.o \
	$(OUTPUT_FOLDER)/utility.o \
	$(OUTPUT_FOLDER)/shell.o \
	$(OUTPUT_FOLDER)/kprintf.o \
	$(OUTPUT_FOLDER)/gdt.o \
	$(OUTPUT_FOLDER)/string.o \
	$(OUTPUT_FOLDER)/disk.o \
	$(OUTPUT_FOLDER)/fs_cache.o \
	$(OUTPUT_FOLDER)/dma.o \
	$(OUTPUT_FOLDER)/pci_hotplug.o \
	$(OUTPUT_FOLDER)/forensic.o \
	$(OUTPUT_FOLDER)/memory.o \
	$(OUTPUT_FOLDER)/memory_test.o \
	$(OUTPUT_FOLDER)/ext2.o \
	$(OUTPUT_FOLDER)/fs_test.o \
	$(OUTPUT_FOLDER)/paging.o \
	$(OUTPUT_FOLDER)/process.o \
	$(OUTPUT_FOLDER)/syscall.o \
	$(OUTPUT_FOLDER)/physmem.o \
	$(OUTPUT_FOLDER)/scheduler.o \
	$(OUTPUT_FOLDER)/context_switch.o \
	$(OUTPUT_FOLDER)/interrupt_handler.o \
	$(OUTPUT_FOLDER)/paging_handler.o \
	$(OUTPUT_FOLDER)/syscall_handler.o

# Pattern rules
$(OUTPUT_FOLDER)/%.o : $(SOURCE_FOLDER)/%.c
	@mkdir -p $(OUTPUT_FOLDER)
	@$(CC) $(CFLAGS) -c $< -o $@

$(OUTPUT_FOLDER)/%.o : $(SOURCE_FOLDER)/cpu/%.c
	@mkdir -p $(OUTPUT_FOLDER)
	@$(CC) $(CFLAGS) -c $< -o $@

$(OUTPUT_FOLDER)/%.o : $(SOURCE_FOLDER)/stdlib/%.c
	@mkdir -p $(OUTPUT_FOLDER)
	@$(CC) $(CFLAGS) -c $< -o $@

$(OUTPUT_FOLDER)/%.o : $(USER_DIR)/%.c
	@mkdir -p $(OUTPUT_FOLDER)
	@$(CC) $(CFLAGS) -c $< -o $@

$(OUTPUT_FOLDER)/%.o : $(USER_DIR)/%.h
	@mkdir -p $(OUTPUT_FOLDER)
	@$(CC) $(CFLAGS) -c $< -o $@

$(OUTPUT_FOLDER)/kernel_entry.o: $(SOURCE_FOLDER)/kernel-entrypoint.s
	@mkdir -p $(OUTPUT_FOLDER)
	@$(ASM) $(AFLAGS) $< -o $@

$(OUTPUT_FOLDER)/%.o : $(SOURCE_FOLDER)/filesystem/%.c
	@mkdir -p $(OUTPUT_FOLDER)
	@$(CC) $(CFLAGS) -c $< -o $@

# $(OUTPUT_FOLDER)/scheduler.o: $(SOURCE_FOLDER)/scheduler/%.c
# 	@mkdir -p $(OUTPUT_FOLDER)
# 	@$(CC) $(CFLAGS) -c $< -o $@

$(OUTPUT_FOLDER)/context_switch.o: $(SOURCE_FOLDER)/context-switch.s
	@mkdir -p $(OUTPUT_FOLDER)
	@$(ASM) $(AFLAGS) $< -o $@

$(OUTPUT_FOLDER)/interrupt_handler.o: $(SOURCE_FOLDER)/interrupt-handler.s
	@mkdir -p $(OUTPUT_FOLDER)
	@$(ASM) $(AFLAGS) $< -o $@

$(OUTPUT_FOLDER)/paging_handler.o: $(SOURCE_FOLDER)/page-fault-handler.s
	@mkdir -p $(OUTPUT_FOLDER)
	@$(ASM) $(AFLAGS) $< -o $@

$(OUTPUT_FOLDER)/syscall_handler.o: $(SOURCE_FOLDER)/syscall-handler.s
	@mkdir -p $(OUTPUT_FOLDER)
	@$(ASM) $(AFLAGS) $< -o $@

$(OUTPUT_FOLDER)/crt0.o: $(SOURCE_FOLDER)/crt0.s
	@mkdir -p $(OUTPUT_FOLDER)
	@$(ASM) $(AFLAGS) $< -o $@


build_user:
	@chmod +x $(USER_BUILD_SH)
	@echo "Building user‐mode shell…"
	@$(SHELL) -ec "cd $(USER_DIR) && ./build_user.sh"

# Build kernel
kernel: $(OBJ)
	@echo "Linking kernel ELF"
	@$(LD) $(LFLAGS) -o $(OUTPUT_FOLDER)/kernel $(OBJ)

# ISO generation
iso: kernel
	@mkdir -p $(OUTPUT_FOLDER)/iso/boot/grub
	@cp $(OUTPUT_FOLDER)/kernel $(OUTPUT_FOLDER)/iso/boot/
	@cp other/grub1 $(OUTPUT_FOLDER)/iso/boot/grub/
	@cp $(SOURCE_FOLDER)/menu.lst $(OUTPUT_FOLDER)/iso/boot/grub/
	@genisoimage -R -b boot/grub/grub1 -no-emul-boot -boot-load-size 4 -A os \
		-input-charset utf8 -quiet -boot-info-table \
		-o $(OUTPUT_FOLDER)/$(ISO_NAME).iso $(OUTPUT_FOLDER)/iso
	@rm -rf $(OUTPUT_FOLDER)/iso

# Create virtual disk
disk:
	@mkdir -p $(OUTPUT_FOLDER)
	@qemu-img create -f raw $(OUTPUT_FOLDER)/$(DISK_NAME).bin 4M

# Aggregate targets
build: build_user kernel iso
all: disk build

# Run under QEMU (headless mode)
run: all
	@qemu-system-i386 \
		-drive file=$(OUTPUT_FOLDER)/$(DISK_NAME).bin,format=raw,if=ide,index=0,media=disk \
		-cdrom $(OUTPUT_FOLDER)/$(ISO_NAME).iso

# Run with GDB debugging support
debug-gdb: all
	@qemu-system-i386 -s -S \
		-drive file=$(OUTPUT_FOLDER)/$(DISK_NAME).bin,format=raw,if=ide,index=0,media=disk \
		-cdrom $(OUTPUT_FOLDER)/$(ISO_NAME).iso

# Run and test the ASCII logo
test-logo: all
	@timeout 15s qemu-system-i386 \
		-drive file=$(OUTPUT_FOLDER)/$(DISK_NAME).bin,format=raw,if=ide,index=0,media=disk \
		-cdrom $(OUTPUT_FOLDER)/$(ISO_NAME).iso || true
	@echo "Logo test completed!"

# Run with debug output to file
debug: all
	@qemu-system-i386 -serial file:$(OUTPUT_FOLDER)/debug_output.txt \
		-drive file=$(OUTPUT_FOLDER)/$(DISK_NAME).bin,format=raw,if=ide,index=0,media=disk \
		-cdrom $(OUTPUT_FOLDER)/$(ISO_NAME).iso &
	@echo "QEMU started with debug capture. Check $(OUTPUT_FOLDER)/debug_output.txt"

# Clean
clean:
	@rm -rf $(OUTPUT_FOLDER)/*.o $(OUTPUT_FOLDER)/kernel $(OUTPUT_FOLDER)/*.iso

# Kompilasi shell_user_binary.h hanya jika ingin digunakan secara terpisah,
# tapi JANGAN link shell_user_binary.o ke kernel jika sudah di-include sebagai header di kernel.c

# $(OUTPUT_FOLDER)/shell_user_binary.o: $(USER_DIR)/shell_user_binary.h
#	@mkdir -p $(OUTPUT_FOLDER)
#	@$(CC) $(CFLAGS) -c -x c $(USER_DIR)/shell_user_binary.h -o $@
