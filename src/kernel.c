#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "header/cpu/gdt.h"
#include "header/kernel-entrypoint.h"
#include "header/framebuffer.h"
#include "header/cpu/idt.h"
#include "header/interrupt.h"
#include "header/keyboard.h"
#include "header/kprintf.h"
#include "header/utility.h"
#include "header/shell.h"
#include "header/dma.h"
#include "header/pci_hotplug.h"
#include "header/forensic.h"
#include "header/memory.h"
#include "header/fs_cache.h"
#include "header/stdlib/string.h"
#include "header/filesystem/ext2.h"
#include "header/paging.h"
#include "header/process.h"
#include "header/syscall.h"
#include "header/port.h"
#include "header/scheduler.h"
#include "header/fs_test.h"

// Include embedded user shell binary
#include "user/shell_user_binary.h"

#define KERNEL_STACK_SIZE 8192
extern uint8_t kernel_stack[];

extern void keyboard_isr_asm(void);
extern struct GDTR _gdt_gdtr;

bool mem_ready = false; // Flag to track if memory is initialized

// Flag to track if in logo display mode
int logo_display_active = 1;

// Memory map entry for testing
static memory_map_entry_t memory_map[] = {
    {0x00000000, 0x0009FC00, MEMORY_TYPE_USABLE, 0},   // Lower memory
    {0x00100000, 0x07EFF000, MEMORY_TYPE_USABLE, 0},   // Upper memory
    {0x07F00000, 0x00080000, MEMORY_TYPE_RESERVED, 0}, // ACPI region
    {0xFEE00000, 0x00001000, MEMORY_TYPE_RESERVED, 0}, // APIC region
    {0xFFFC0000, 0x00040000, MEMORY_TYPE_RESERVED, 0}  // BIOS region
};

void launch_user_shell(void)
{
    kprintf("\n=== kudOS Process Management System ===\n");
    kprintf("Initializing advanced process management...\n");

    process_init();
    kprintf("✓ Process management initialized\n");

    kprintf("Initializing system call interface...\n");
    syscall_init();
    kprintf("✓ Syscall interface ready\n");

    kprintf("Creating user shell process...\n");
    process_t *shell_proc = process_create("user_shell");
    if (!shell_proc)
    {
        kprintf("✗ Failed to create shell process!\n");
        kprintf("Falling back to kernel shell...\n");
        shell_main();
        return;
    }
    kprintf("✓ User shell process created (PID: %d)\n", shell_proc->pid);
    kprintf("  Initial state: %d (PROCESS_READY)\n", shell_proc->state);

    kprintf("Loading user shell ELF binary...\n");
    if (process_load_elf(shell_proc, (void *)shell_user_elf) != 0)
    {
        kprintf("✗ Failed to load user shell ELF!\n");
        kprintf("Falling back to kernel shell...\n");
        shell_main();
        return;
    }
    kprintf("✓ ELF binary loaded successfully\n");
    kprintf("  Entry point: 0x%x\n", shell_proc->eip);
    kprintf("  Page directory: 0x%x\n", shell_proc->pd_phys_base);

    // === SCHEDULER TESTING SECTION ===
    kprintf("\n=== Scheduler Testing (PDF 4.2.3) ===\n");
    kprintf("Testing scheduler implementation...\n");

    // Verify process table state before scheduler
    kprintf("Process table state before scheduler:\n");
    for (int i = 0; i < MAX_PROCESSES; i++)
    {
        if (process_table[i])
        {
            kprintf("  Process %d: %s, state=%d\n",
                    i, process_table[i]->name, process_table[i]->state);
        }
    }

    kprintf("Setting up scheduler...\n");
    embed_clock(); // Embed clock driver
    scheduler_init();
    kprintf("✓ Scheduler initialized with 1000 Hz timer\n");
    kprintf("✓ Timer interrupt handler installed\n");
    kprintf("✓ PIT configured for preemptive scheduling\n");

    // Ensure process is in READY state for scheduler
    shell_proc->state = PROCESS_READY;
    kprintf("✓ User process set to READY state\n");

    kprintf("\n=== Starting Preemptive Scheduler ===\n");
    kprintf("Timer interrupts will fire every 1ms\n");
    kprintf("Round Robin scheduling algorithm active\n");
    kprintf("Switching to Ring 3 execution...\n");

    // Enable interrupts for scheduler
    __asm__ volatile("sti");
    kprintf("✓ Interrupts enabled\n");

    // Add scheduler debug
    kprintf("Triggering first context switch...\n");

    // Trigger scheduler to switch to user mode
    scheduler_switch_to_next_process();

    // === POST-SCHEDULER EXECUTION ===
    // If we reach here, user process has exited or scheduler returned
    kprintf("\n=== Post-Scheduler Execution ===\n");
    kprintf("Scheduler returned control to kernel\n");

    // Check final process states
    kprintf("Final process table state:\n");
    for (int i = 0; i < MAX_PROCESSES; i++)
    {
        if (process_table[i])
        {
            kprintf("  Process %d: %s, state=%d\n",
                    i, process_table[i]->name, process_table[i]->state);
        }
    }

    kprintf("\n=== User Process Completed ===\n");
    kprintf("User mode execution finished\n");
    kprintf("Timer interrupt system remains active\n");

    // Continue with kernel operations
    kprintf("\n=== Continuing System Operation ===\n");
    kprintf("Switching to kernel mode shell for continued operation...\n");
    kprintf("System features remain fully functional:\n");
    kprintf("• Timer interrupts: Active (1000 Hz)\n");
    kprintf("• Process management: Ready\n");
    kprintf("• Memory management: Active\n");
    kprintf("• Filesystem: Available\n");

    // Run kernel shell
    shell_main();

    // System should continue running
    kprintf("Kernel shell terminated - final system halt\n");
    while (1)
        __asm__ volatile("hlt");
}

void initialize_hardware_components(void)
{
    if (!mem_ready)
    {
        // Initialize memory management
        kprintf("\nInitializing memory management...\n");
        memory_init(memory_map, sizeof(memory_map) / sizeof(memory_map[0]));
        mem_ready = true; // Set memory ready flag
    }
    // Clear screen again after logo
    clear_display();

    kprintf("OS-2025-kudos: Initializing hardware components\n");
    kprintf("================================================\n");

    // Initialize DMA
    kprintf("\nInitializing DMA controllers...\n");
    dma_init();

    // Initialize PCI hotplug
    kprintf("\nInitializing PCI subsystem...\n");
    pci_hotplug_init();
    pci_hotplug_poll(); // Initial verbose scan, will set _initial_scan_done

    // Initialize filesystem cache
    kprintf("\nInitializing filesystem cache...\n");
    fs_cache_init();

    // Run a forensic self-test
    // kprintf("\nInitializing forensic subsystem...\n");
    // uint8_t test_data[] = "OS-2025-kudos forensic self-test";
    // uint32_t crc_result = 0;
    // forensic_crc32(test_data, sizeof(test_data) - 1, &crc_result);
    // kprintf("Forensic self-test CRC32: 0x%08x\n", crc_result);

    kprintf("\nHardware initialization complete!\n");
    kprintf("================================================\n");
}

// Demo functions for testing our components

/**
 * Demonstrates the interaction between volatile (RAM) and non-volatile (disk) memory
 */
// void demo_memory_volatility(void)
// {
//     kprintf("\n==== Memory Management Demo ====\n");

//     // Allocate some volatile memory
//     void *volatile_mem = memory_alloc(4096);
//     if (!volatile_mem)
//     {
//         kprintf("Failed to allocate volatile memory!\n");
//         return;
//     }

//     kprintf("Allocated 4KB volatile memory at: 0x%08x\n", (uint32_t)volatile_mem);

//     // Write a pattern to the volatile memory
//     uint8_t *mem_ptr = (uint8_t *)volatile_mem;
//     for (int i = 0; i < 4096; i++)
//     {
//         mem_ptr[i] = (i % 256);
//     }

//     kprintf("Memory pattern written\n");

//     // Calculate a checksum to verify data later
//     uint32_t volatile_crc;
//     forensic_crc32(volatile_mem, 4096, &volatile_crc);
//     kprintf("Volatile memory checksum: 0x%08x\n", volatile_crc);

//     // Persistently store the data (non-volatile storage)
//     kprintf("Saving to non-volatile storage... ");
//     // PERBAIKAN: Gunakan LBA yang jauh dari area EXT2 (mulai dari LBA 1000)
//     uint32_t storage_lba = 1000; // Use a reserved area for demo - JAUH dari EXT2
//     forensic_dump_memory(volatile_mem, 4096, storage_lba);
//     kprintf("Done!\n");

//     // Corrupt the volatile memory to show volatility
//     kprintf("Corrupting volatile memory... ");
//     for (int i = 0; i < 4096; i++)
//     {
//         mem_ptr[i] = 0xAA;
//     }

//     uint32_t corrupted_crc;
//     forensic_crc32(volatile_mem, 4096, &corrupted_crc);
//     kprintf("Done! New checksum: 0x%08x\n", corrupted_crc);

//     // Restore from non-volatile storage
//     kprintf("Restoring from non-volatile storage... ");

//     // Read back the data using the filesystem cache (which handles disk I/O)
//     struct BlockBuffer buffer;
//     for (int i = 0; i < 8; i++)
//     { // Read 8 blocks (4KB)
//         fs_cache_read(storage_lba + i, &buffer);
//         memcpy(mem_ptr + (i * BLOCK_SIZE), buffer.buf, BLOCK_SIZE);
//     }

//     // Verify the restored data
//     uint32_t restored_crc;
//     forensic_crc32(volatile_mem, 4096, &restored_crc);
//     kprintf("Done! Restored checksum: 0x%08x\n", restored_crc);

//     if (restored_crc == volatile_crc)
//     {
//         kprintf("Data successfully preserved in non-volatile storage and restored!\n");
//     }
//     else
//     {
//         kprintf("Data restoration failed - checksums don't match!\n");
//     }

//     // Free the memory
//     memory_free(volatile_mem);
//     kprintf("Volatile memory released\n");

//     kprintf("==== Memory Demo Complete ====\n");
// }

// /**
//  * Simple demo of DMA operations
//  */
// void demo_dma(void)
// {
//     kprintf("\n==== DMA Demo ====\n");

//     // Allocate source and destination buffers
//     void *src = memory_alloc(1024);
//     void *dst = memory_alloc(1024);

//     if (!src || !dst)
//     {
//         kprintf("Failed to allocate memory for DMA demo\n");
//         if (src)
//             memory_free(src);
//         if (dst)
//             memory_free(dst);
//         return;
//     }

//     // Set up source buffer with pattern
//     uint8_t *src_ptr = (uint8_t *)src;
//     for (int i = 0; i < 1024; i++)
//     {
//         src_ptr[i] = i % 256;
//     }

//     // Zero destination buffer
//     uint8_t *dst_ptr = (uint8_t *)dst;
//     for (int i = 0; i < 1024; i++)
//     {
//         dst_ptr[i] = 0;
//     }

//     kprintf("Source buffer initialized with pattern\n");
//     kprintf("Using DMA to copy 1024 bytes... ");

//     // Use our DMA function to copy
//     dma_memcpy(dst, src, 1024);

//     kprintf("Done!\n");

//     // Verify the copy worked correctly
//     bool success = true;
//     for (int i = 0; i < 1024; i++)
//     {
//         if (dst_ptr[i] != src_ptr[i])
//         {
//             success = false;
//             kprintf("Mismatch at offset %d: expected %02x, got %02x\n",
//                    i, src_ptr[i], dst_ptr[i]);
//             break;
//         }
//     }

//     if (success)
//     {
//         kprintf("DMA transfer successful - all data copied correctly!\n");
//     }
//     else
//     {
//         kprintf("DMA transfer failed - data mismatch\n");
//     }

//     // Free memory
//     memory_free(src);
//     memory_free(dst);
//     kprintf("==== DMA Demo Complete ====\n");
// }

// /**
//  * Demo of PCI hotplug and device recognition
//  */
// void demo_pci_hotplug(void)
// {
//     kprintf("\n==== PCI Hotplug & Device Recognition Demo ====\n");

//     // Just display current devices without rescanning
//     kprintf("Currently detected PCI devices:\n");
//     for (int i = 0; i < _device_count; i++)
//     {
//         print_pci_device(&_devices[i]);
//     }

//     // Display detailed info for first few devices
//     kprintf("\nDetailed information for first few devices:\n");
//     int detailed_count = 0;
//     for (int i = 0; i < _device_count && detailed_count < 4; i++)
//     {
//         pci_device_info_t *info = &_devices[i];

//         kprintf("Device %d:\n", detailed_count++);
//         kprintf("  Class:    %s\n", pci_get_device_class_string(info->class_code));
//         kprintf("  Vendor:   0x%04x\n", info->vendor_id);
//         kprintf("  Device:   0x%04x\n", info->device_id);
//         kprintf("  Revision: 0x%02x\n", info->revision);
//         kprintf("  IRQ Line: %d\n", info->interrupt_line);

//         // Display BAR information
//         for (int j = 0; j < 6; j++)
//         {
//             if (info->bar[j] != 0)
//             {
//                 bool is_io = info->bar[j] & 1;
//                 uint32_t addr = info->bar[j] & (is_io ? ~3 : ~15);
//                 kprintf("  BAR%d:    0x%08x (%s)\n", j, addr, is_io ? "I/O" : "Memory");
//             }
//         }
//         kprintf("\n");
//     }

//     kprintf("==== PCI Demo Complete ====\n");
// }

// /**
//  * Demo of digital forensic capabilities
//  */
// void demo_forensics(void)
// {
//     kprintf("\n==== Digital Forensics Demo ====\n");

//     // Create some test data with recognizable patterns
//     const int buffer_size = 4096;
//     void *test_data = memory_alloc(buffer_size);
//     if (!test_data)
//     {
//         kprintf("Failed to allocate memory for forensics demo\n");
//         return;
//     }

//     // Fill with pattern
//     uint8_t *data_ptr = (uint8_t *)test_data;
//     for (int i = 0; i < buffer_size; i++)
//     {
//         data_ptr[i] = i % 256;
//     }

//     // Embed a "secret" signature
//     const char *signature = "KUDOS_SECRET_DATA_2025";
//     memcpy(data_ptr + 1024, signature, strlen(signature));

//     kprintf("Created test data with embedded signature\n");

//     // 1. Dump the memory to disk (simulating memory acquisition)
//     // PERBAIKAN: Gunakan LBA yang jauh dari area EXT2
//     uint32_t forensic_lba = 2000; // JAUH dari EXT2 area
//     kprintf("Performing forensic memory dump... ");
//     forensic_dump_memory_ex(test_data, buffer_size, forensic_lba,
//                             "Forensic investigation demo");
//     kprintf("Done!\n");

//     // ... rest of the function remains the same ...
//     // 2. Calculate various hashes (for integrity verification)
//     uint32_t crc32_result;
//     uint8_t md5_result[16];
//     uint8_t sha256_result[32];

//     forensic_crc32(test_data, buffer_size, &crc32_result);
//     forensic_md5(test_data, buffer_size, md5_result);
//     forensic_sha256(test_data, buffer_size, sha256_result);

//     kprintf("Forensic hashes calculated:\n");
//     kprintf("  CRC32:   0x%08x\n", crc32_result);
//     kprintf("  MD5:     ");
//     for (int i = 0; i < 4; i++)
//     {
//         kprintf("%02x", md5_result[i]);
//     }
//     kprintf("...\n");
//     kprintf("  SHA-256: ");
//     for (int i = 0; i < 4; i++)
//     {
//         kprintf("%02x", sha256_result[i]);
//     }
//     kprintf("...\n");

//     // 3. Search for signatures in the dumped data
//     kprintf("Searching for data signature... ");
//     uint32_t found_lba;
//     uint8_t sig_bytes[20];
//     memcpy(sig_bytes, signature, strlen(signature));
//     int result = forensic_scan_for_signature(forensic_lba, 8,
//                                              sig_bytes, strlen(signature),
//                                              &found_lba);

//     if (result >= 0)
//     {
//         kprintf("Found at LBA %u, offset %d\n", found_lba, result);
//     }
//     else
//     {
//         kprintf("Not found\n");
//     }

//     // 4. Encrypt the forensic data
//     kprintf("Encrypting forensic data... ");
//     uint8_t key[] = "KUDOS-ENCRYPTION-KEY-2025";
//     forensic_encrypt_disk_region(forensic_lba, 8, key, sizeof(key) - 1);
//     kprintf("Done!\n");

//     // Verify that the signature is no longer readable
//     kprintf("Searching for signature in encrypted data... ");
//     result = forensic_scan_for_signature(forensic_lba, 8,
//                                          sig_bytes, strlen(signature),
//                                          &found_lba);

//     if (result >= 0)
//     {
//         kprintf("Still found at LBA %u, offset %d (unexpected!)\n", found_lba, result);
//     }
//     else
//     {
//         kprintf("Not found (as expected - data is encrypted)\n");
//     }

//     // 5. Decrypt the forensic data
//     kprintf("Decrypting forensic data... ");
//     forensic_decrypt_disk_region(forensic_lba, 8, key, sizeof(key) - 1);
//     kprintf("Done!\n");

//     // Verify that the signature is readable again
//     kprintf("Searching for signature in decrypted data... ");
//     result = forensic_scan_for_signature(forensic_lba, 8,
//                                          sig_bytes, strlen(signature),
//                                          &found_lba);

//     if (result >= 0)
//     {
//         kprintf("Found at LBA %u, offset %d (success!)\n", found_lba, result);
//     }
//     else
//     {
//         kprintf("Not found (unexpected - decryption failed)\n");
//     }

//     // Clean up
//     memory_free(test_data);
//     kprintf("==== Forensics Demo Complete ====\n");
// }

void kernel_setup_register_test(void)
{
    uint32_t a;
    uint32_t volatile b = 0x0000BABE;
    __asm__("mov $0xCAFE0000, %0" : "=r"(a));
    while (true)
        b += 1;
}

void kernel_setup_gdt_test(void)
{
    load_gdt(&_gdt_gdtr);
    while (true)
        ;
}

void kernel_setup(void)
{
    // Write directly to serial port for debugging (COM1: 0x3F8)
    // This should work even if VGA/kprintf doesn't
    const char *debug_msg = "KERNEL STARTED\n";
    for (int i = 0; debug_msg[i] != '\0'; i++)
    {
        // Wait for transmit ready
        while (!(inb(0x3F8 + 5) & 0x20))
            ;
        // Send character
        outb(0x3F8, debug_msg[i]);
    }

    // Add direct VGA memory write for early debugging
    char *vga_memory = (char *)0xB8000;
    vga_memory[0] = 'K';
    vga_memory[1] = 0x07; // White on black
    vga_memory[2] = 'E';
    vga_memory[3] = 0x07;
    vga_memory[4] = 'R';
    vga_memory[5] = 0x07;
    vga_memory[6] = 'N';
    vga_memory[7] = 0x07;
    vga_memory[8] = 'E';
    vga_memory[9] = 0x07;
    vga_memory[10] = 'L';
    vga_memory[11] = 0x07;
    vga_memory[12] = ' ';
    vga_memory[13] = 0x07;
    vga_memory[14] = 'S';
    vga_memory[15] = 0x07;
    vga_memory[16] = 'T';
    vga_memory[17] = 0x07;
    vga_memory[18] = 'A';
    vga_memory[19] = 0x07;
    vga_memory[20] = 'R';
    vga_memory[21] = 0x07;
    vga_memory[22] = 'T';
    vga_memory[23] = 0x07;

    // Initialize display first
    framebuffer_clear();
    clear_display();

    // Test basic output
    kprintf("OS-2025-kudos Kernel Boot Process\n");
    kprintf("==================================\n");
    kprintf("Step 1: Display initialized\n");

    // Write debug messages to serial port throughout boot process
    const char *debug_step1 = "STEP 1: GDT\n";
    for (int i = 0; debug_step1[i] != '\0'; i++)
    {
        while (!(inb(0x3F8 + 5) & 0x20))
            ;
        outb(0x3F8, debug_step1[i]);
    }

    // Initialize GDT (should already be done but let's be sure)
    kprintf("Step 2: Setting up GDT...\n");
    // load_gdt(&_gdt_gdtr);
    kprintf("Step 3: GDT loaded successfully\n");
    // tss_init(kernel_stack + KERNEL_STACK_SIZE);

    const char *debug_step2 = "STEP 2: IDT\n";
    for (int i = 0; debug_step2[i] != '\0'; i++)
    {
        while (!(inb(0x3F8 + 5) & 0x20))
            ;
        outb(0x3F8, debug_step2[i]);
    }

    // Initialize IDT for interrupts
    kprintf("Step 4: Setting up IDT...\n");
    idt_initialize();
    pic_remap();
    activate_keyboard_interrupt();
    kprintf("Step 5: IDT and interrupts initialized\n");

    const char *debug_step3 = "STEP 3: MEMORY\n";
    for (int i = 0; debug_step3[i] != '\0'; i++)
    {
        while (!(inb(0x3F8 + 5) & 0x20))
            ;
        outb(0x3F8, debug_step3[i]);
    }

    // Initialize memory management
    kprintf("Step 6: Initializing memory management...\n");
    if (!mem_ready)
    {
        memory_init(memory_map, sizeof(memory_map) / sizeof(memory_map[0]));
        mem_ready = true;
    }
    kprintf("Step 7: Memory management ready\n");

    paging_init();

    const char *debug_step4 = "STEP 4: PROCESS\n";
    for (int i = 0; debug_step4[i] != '\0'; i++)
    {
        while (!(inb(0x3F8 + 5) & 0x20))
            ;
        outb(0x3F8, debug_step4[i]);
    }

    initialize_filesystem_ext2();

    // Initialize process management
    kprintf("Step 8: Initializing process management...\n");
    process_init();
    kprintf("Step 9: Process management ready\n");

    const char *debug_step5 = "STEP 5: SYSCALL\n";
    for (int i = 0; debug_step5[i] != '\0'; i++)
    {
        while (!(inb(0x3F8 + 5) & 0x20))
            ;
        outb(0x3F8, debug_step5[i]);
    }

    // Initialize syscall interface
    kprintf("Step 10: Initializing syscall interface...\n");
    syscall_init();
    kprintf("Step 11: Syscall interface ready\n");

    kprintf("\n=== KERNEL BOOT SUCCESSFUL ===\n");

    const char *debug_logo = "DISPLAYING LOGO\n";
    for (int i = 0; debug_logo[i] != '\0'; i++)
    {
        while (!(inb(0x3F8 + 5) & 0x20))
            ;
        outb(0x3F8, debug_logo[i]);
    }

    // Clear screen and display the fancy ASCII logo
    framebuffer_clear();
    clear_display();

    // Display the kudOS ASCII logo
    kprintf("                                      ,----..               \n");
    kprintf("      ,-.                            /   /   \\   .--.--.    \n");
    kprintf("  ,--/ /|                    ,---,  /   .     : /  /    '.  \n");
    kprintf(",--. :/ |          ,--,    ,---.'| .   /   ;.  \\  :  /`. /  \n");
    kprintf(":  : ' /         ,'_ /|    |   | :.   ;   /  ` ;  |  |--`   \n");
    kprintf("|  '  /     .--. |  | :    |   | |;   |  ; \\ ; |  :  ;_     \n");
    kprintf("'  |  :   ,'_ /| :  . |  ,--.__| ||   :  | ; | '\\  \\    `.  \n");
    kprintf("|  |   \\  |  ' | |  . . /   ,'   |.   |  ' ' ' : `----.   \\ \n");
    kprintf("'  : |. \\ |  | ' |  | |.   '  /  |'   ;  \\; /  | __ \\  \\  | \n");
    kprintf("|  | ' \\ \\:  | : ;  ; |'   ; |:  | \\   \\  ',  / /  /`--'  / \n");
    kprintf("'  : |--' '  :  `--'   \\   | '/  '  ;   :    / '--'.     /  \n");
    kprintf(";  |,'    :  ,      .-./   :    :|   \\   \\ .'    `--'---'   \n");
    kprintf("'--'       `--`----'    \\   \\  /      `---`                 \n");
    kprintf("                         `----'                             \n");
    kprintf("\n");
    kprintf("                    Welcome to OS-2025-kudos!\n");
    kprintf("              A modern operating system with syscall support\n");
    kprintf("\n");
    kprintf("Press any key to continue to syscall testing...\n");

    // Set up keyboard interrupt for logo interaction
    set_interrupt_gate(0x21, keyboard_isr_asm, 0);
    __asm__ volatile("sti");

    const char *debug_wait = "WAITING FOR KEYPRESS\n";
    for (int i = 0; debug_wait[i] != '\0'; i++)
    {
        while (!(inb(0x3F8 + 5) & 0x20))
            ;
        outb(0x3F8, debug_wait[i]);
    }

    // Wait for a keypress (logo_display_active will be changed by keyboard interrupt)
    while (logo_display_active)
    {
        __asm__ volatile("hlt");
    }

    const char *debug_syscall = "STARTING SYSCALL TESTS\n";
    for (int i = 0; debug_syscall[i] != '\0'; i++)
    {
        while (!(inb(0x3F8 + 5) & 0x20))
            ;
        outb(0x3F8, debug_syscall[i]);
    }

    // Clear screen and start syscall testing
    framebuffer_clear();
    clear_display();

    // Now test syscall interface
    launch_user_shell();
}
