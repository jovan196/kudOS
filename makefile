# Compiler & Linker
ASM           = nasm
CC            = gcc
LD            = ld

# Directories
SOURCE_FOLDER = src
OUTPUT_FOLDER = bin
ISO_NAME      = OS2025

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
	$(OUTPUT_FOLDER)/mutex.o \
	$(OUTPUT_FOLDER)/scheduler.o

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

$(OUTPUT_FOLDER)/kernel_entry.o: $(SOURCE_FOLDER)/kernel-entrypoint.s
	@mkdir -p $(OUTPUT_FOLDER)
	@$(ASM) $(AFLAGS) $< -o $@

$(OUTPUT_FOLDER)/%.o : $(SOURCE_FOLDER)/filesystem/%.c
	@mkdir -p $(OUTPUT_FOLDER)
	@$(CC) $(CFLAGS) -c $< -o $@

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
build: kernel iso
all: disk build

run: all
	@qemu-system-i386 \
		-accel tcg \
		-cpu qemu32 \
		-m 64M \
		-machine pc \
		-drive file=$(OUTPUT_FOLDER)/$(DISK_NAME).bin,format=raw,if=ide,index=0,media=disk \
		-cdrom $(OUTPUT_FOLDER)/$(ISO_NAME).iso \
		-no-reboot \
		-no-shutdown 2>/dev/null || true

# Alternative run target with different settings
run-alt: all
	@qemu-system-i386 \
		-machine pc-i440fx-2.12 \
		-cpu pentium2 \
		-m 128M \
		-drive file=$(OUTPUT_FOLDER)/$(DISK_NAME).bin,format=raw,if=ide,index=0,media=disk \
		-cdrom $(OUTPUT_FOLDER)/$(ISO_NAME).iso

# Minimal run target (most basic)
run-minimal: all
	@qemu-system-i386 \
		-drive file=$(OUTPUT_FOLDER)/$(DISK_NAME).bin,format=raw,if=ide \
		-cdrom $(OUTPUT_FOLDER)/$(ISO_NAME).iso

# Original run target (may cause QEMU assertion error)
run-original: all
	@qemu-system-i386 \
		-drive file=$(OUTPUT_FOLDER)/$(DISK_NAME).bin,format=raw,if=ide,index=0,media=disk \
		-cdrom $(OUTPUT_FOLDER)/$(ISO_NAME).iso

# Run with GDB debugging support
debug-gdb: all
	@qemu-system-i386 -s -S \
		-accel tcg \
		-cpu qemu32 \
		-m 64M \
		-machine pc \
		-drive file=$(OUTPUT_FOLDER)/$(DISK_NAME).bin,format=raw,if=ide,index=0,media=disk \
		-cdrom $(OUTPUT_FOLDER)/$(ISO_NAME).iso

# Run and test the ASCII logo
test-logo: all
	@timeout 15s qemu-system-i386 \
		-accel tcg \
		-cpu qemu32 \
		-m 64M \
		-machine pc \
		-drive file=$(OUTPUT_FOLDER)/$(DISK_NAME).bin,format=raw,if=ide,index=0,media=disk \
		-cdrom $(OUTPUT_FOLDER)/$(ISO_NAME).iso || true
	@echo "Logo test completed!"

# Run with debug output to file
debug: all
	@qemu-system-i386 \
		-accel tcg \
		-cpu qemu32 \
		-m 64M \
		-machine pc \
		-serial file:$(OUTPUT_FOLDER)/debug_output.txt \
		-drive file=$(OUTPUT_FOLDER)/$(DISK_NAME).bin,format=raw,if=ide,index=0,media=disk \
		-cdrom $(OUTPUT_FOLDER)/$(ISO_NAME).iso \
		-no-reboot \
		-d int,cpu_reset &
	@echo "QEMU started with debug capture. Check $(OUTPUT_FOLDER)/debug_output.txt"

# Clean
clean:
	@rm -rf $(OUTPUT_FOLDER)/*.o $(OUTPUT_FOLDER)/kernel $(OUTPUT_FOLDER)/*.iso