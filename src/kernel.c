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
#include "header/mutex.h"  // Add mutex header
#include "header/scheduler.h"  // Add scheduler header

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

void launch_user_shell(void) {
    printf("\nInitializing process management...\n");
    process_init();
    
    printf("Initializing syscall interface...\n");
    syscall_init();
    
    printf("Creating user shell process...\n");
    process_t* shell_proc = process_create("user_shell");
    if (!shell_proc) {
        printf("Failed to create shell process!\n");
        while(1) __asm__ volatile("hlt");
    }
    
    printf("Loading user shell ELF binary...\n");
    // Load the embedded shell binary
    if (process_load_elf(shell_proc, (void*)shell_user_elf) != 0) {
        printf("Failed to load user shell ELF!\n");
        while(1) __asm__ volatile("hlt");
    }
    
    printf("Launching user shell in Ring 3...\n");
    printf("=== SWITCHING TO USER MODE ===\n\n");
    
    // Launch the user process
    process_launch_user(shell_proc);
    
    // Should not reach here
    printf("ERROR: Returned from user mode!\n");
    while(1) __asm__ volatile("hlt");
}

void initialize_hardware_components(void)
{
    if (!mem_ready) {
            // Initialize memory management
        printf("\nInitializing memory management...\n");
        memory_init(memory_map, sizeof(memory_map) / sizeof(memory_map[0]));
        mem_ready = true; // Set memory ready flag
    }
    // Clear screen again after logo
    clear_display();

    printf("OS-2025-kudos: Initializing hardware components\n");
    printf("================================================\n");


    // Initialize DMA
    printf("\nInitializing DMA controllers...\n");
    dma_init();

    // Initialize PCI hotplug
    printf("\nInitializing PCI subsystem...\n");
    pci_hotplug_init();
    pci_hotplug_poll(); // Initial verbose scan, will set _initial_scan_done

    // Initialize filesystem cache
    printf("\nInitializing filesystem cache...\n");
    fs_cache_init();

    // Run a forensic self-test
    // printf("\nInitializing forensic subsystem...\n");
    // uint8_t test_data[] = "OS-2025-kudos forensic self-test";
    // uint32_t crc_result = 0;
    // forensic_crc32(test_data, sizeof(test_data) - 1, &crc_result);
    // printf("Forensic self-test CRC32: 0x%08x\n", crc_result);

    printf("\nHardware initialization complete!\n");
    printf("================================================\n");
}

// Demo functions for testing our components

/**
 * Demonstrates the interaction between volatile (RAM) and non-volatile (disk) memory
 */
// void demo_memory_volatility(void)
// {
//     printf("\n==== Memory Management Demo ====\n");

//     // Allocate some volatile memory
//     void *volatile_mem = memory_alloc(4096);
//     if (!volatile_mem)
//     {
//         printf("Failed to allocate volatile memory!\n");
//         return;
//     }

//     printf("Allocated 4KB volatile memory at: 0x%08x\n", (uint32_t)volatile_mem);

//     // Write a pattern to the volatile memory
//     uint8_t *mem_ptr = (uint8_t *)volatile_mem;
//     for (int i = 0; i < 4096; i++)
//     {
//         mem_ptr[i] = (i % 256);
//     }

//     printf("Memory pattern written\n");

//     // Calculate a checksum to verify data later
//     uint32_t volatile_crc;
//     forensic_crc32(volatile_mem, 4096, &volatile_crc);
//     printf("Volatile memory checksum: 0x%08x\n", volatile_crc);

//     // Persistently store the data (non-volatile storage)
//     printf("Saving to non-volatile storage... ");
//     // PERBAIKAN: Gunakan LBA yang jauh dari area EXT2 (mulai dari LBA 1000)
//     uint32_t storage_lba = 1000; // Use a reserved area for demo - JAUH dari EXT2
//     forensic_dump_memory(volatile_mem, 4096, storage_lba);
//     printf("Done!\n");

//     // Corrupt the volatile memory to show volatility
//     printf("Corrupting volatile memory... ");
//     for (int i = 0; i < 4096; i++)
//     {
//         mem_ptr[i] = 0xAA;
//     }

//     uint32_t corrupted_crc;
//     forensic_crc32(volatile_mem, 4096, &corrupted_crc);
//     printf("Done! New checksum: 0x%08x\n", corrupted_crc);

//     // Restore from non-volatile storage
//     printf("Restoring from non-volatile storage... ");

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
//     printf("Done! Restored checksum: 0x%08x\n", restored_crc);

//     if (restored_crc == volatile_crc)
//     {
//         printf("Data successfully preserved in non-volatile storage and restored!\n");
//     }
//     else
//     {
//         printf("Data restoration failed - checksums don't match!\n");
//     }

//     // Free the memory
//     memory_free(volatile_mem);
//     printf("Volatile memory released\n");

//     printf("==== Memory Demo Complete ====\n");
// }


// /**
//  * Simple demo of DMA operations
//  */
// void demo_dma(void)
// {
//     printf("\n==== DMA Demo ====\n");

//     // Allocate source and destination buffers
//     void *src = memory_alloc(1024);
//     void *dst = memory_alloc(1024);

//     if (!src || !dst)
//     {
//         printf("Failed to allocate memory for DMA demo\n");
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

//     printf("Source buffer initialized with pattern\n");
//     printf("Using DMA to copy 1024 bytes... ");

//     // Use our DMA function to copy
//     dma_memcpy(dst, src, 1024);

//     printf("Done!\n");

//     // Verify the copy worked correctly
//     bool success = true;
//     for (int i = 0; i < 1024; i++)
//     {
//         if (dst_ptr[i] != src_ptr[i])
//         {
//             success = false;
//             printf("Mismatch at offset %d: expected %02x, got %02x\n",
//                    i, src_ptr[i], dst_ptr[i]);
//             break;
//         }
//     }

//     if (success)
//     {
//         printf("DMA transfer successful - all data copied correctly!\n");
//     }
//     else
//     {
//         printf("DMA transfer failed - data mismatch\n");
//     }

//     // Free memory
//     memory_free(src);
//     memory_free(dst);
//     printf("==== DMA Demo Complete ====\n");
// }

// /**
//  * Demo of PCI hotplug and device recognition
//  */
// void demo_pci_hotplug(void)
// {
//     printf("\n==== PCI Hotplug & Device Recognition Demo ====\n");

//     // Just display current devices without rescanning
//     printf("Currently detected PCI devices:\n");
//     for (int i = 0; i < _device_count; i++)
//     {
//         print_pci_device(&_devices[i]);
//     }

//     // Display detailed info for first few devices
//     printf("\nDetailed information for first few devices:\n");
//     int detailed_count = 0;
//     for (int i = 0; i < _device_count && detailed_count < 4; i++)
//     {
//         pci_device_info_t *info = &_devices[i];

//         printf("Device %d:\n", detailed_count++);
//         printf("  Class:    %s\n", pci_get_device_class_string(info->class_code));
//         printf("  Vendor:   0x%04x\n", info->vendor_id);
//         printf("  Device:   0x%04x\n", info->device_id);
//         printf("  Revision: 0x%02x\n", info->revision);
//         printf("  IRQ Line: %d\n", info->interrupt_line);

//         // Display BAR information
//         for (int j = 0; j < 6; j++)
//         {
//             if (info->bar[j] != 0)
//             {
//                 bool is_io = info->bar[j] & 1;
//                 uint32_t addr = info->bar[j] & (is_io ? ~3 : ~15);
//                 printf("  BAR%d:    0x%08x (%s)\n", j, addr, is_io ? "I/O" : "Memory");
//             }
//         }
//         printf("\n");
//     }

//     printf("==== PCI Demo Complete ====\n");
// }

// /**
//  * Demo of digital forensic capabilities
//  */
// void demo_forensics(void)
// {
//     printf("\n==== Digital Forensics Demo ====\n");

//     // Create some test data with recognizable patterns
//     const int buffer_size = 4096;
//     void *test_data = memory_alloc(buffer_size);
//     if (!test_data)
//     {
//         printf("Failed to allocate memory for forensics demo\n");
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

//     printf("Created test data with embedded signature\n");

//     // 1. Dump the memory to disk (simulating memory acquisition)
//     // PERBAIKAN: Gunakan LBA yang jauh dari area EXT2
//     uint32_t forensic_lba = 2000; // JAUH dari EXT2 area
//     printf("Performing forensic memory dump... ");
//     forensic_dump_memory_ex(test_data, buffer_size, forensic_lba,
//                             "Forensic investigation demo");
//     printf("Done!\n");

//     // ... rest of the function remains the same ...
//     // 2. Calculate various hashes (for integrity verification)
//     uint32_t crc32_result;
//     uint8_t md5_result[16];
//     uint8_t sha256_result[32];

//     forensic_crc32(test_data, buffer_size, &crc32_result);
//     forensic_md5(test_data, buffer_size, md5_result);
//     forensic_sha256(test_data, buffer_size, sha256_result);

//     printf("Forensic hashes calculated:\n");
//     printf("  CRC32:   0x%08x\n", crc32_result);
//     printf("  MD5:     ");
//     for (int i = 0; i < 4; i++)
//     {
//         printf("%02x", md5_result[i]);
//     }
//     printf("...\n");
//     printf("  SHA-256: ");
//     for (int i = 0; i < 4; i++)
//     {
//         printf("%02x", sha256_result[i]);
//     }
//     printf("...\n");

//     // 3. Search for signatures in the dumped data
//     printf("Searching for data signature... ");
//     uint32_t found_lba;
//     uint8_t sig_bytes[20];
//     memcpy(sig_bytes, signature, strlen(signature));
//     int result = forensic_scan_for_signature(forensic_lba, 8,
//                                              sig_bytes, strlen(signature),
//                                              &found_lba);

//     if (result >= 0)
//     {
//         printf("Found at LBA %u, offset %d\n", found_lba, result);
//     }
//     else
//     {
//         printf("Not found\n");
//     }

//     // 4. Encrypt the forensic data
//     printf("Encrypting forensic data... ");
//     uint8_t key[] = "KUDOS-ENCRYPTION-KEY-2025";
//     forensic_encrypt_disk_region(forensic_lba, 8, key, sizeof(key) - 1);
//     printf("Done!\n");

//     // Verify that the signature is no longer readable
//     printf("Searching for signature in encrypted data... ");
//     result = forensic_scan_for_signature(forensic_lba, 8,
//                                          sig_bytes, strlen(signature),
//                                          &found_lba);

//     if (result >= 0)
//     {
//         printf("Still found at LBA %u, offset %d (unexpected!)\n", found_lba, result);
//     }
//     else
//     {
//         printf("Not found (as expected - data is encrypted)\n");
//     }

//     // 5. Decrypt the forensic data
//     printf("Decrypting forensic data... ");
//     forensic_decrypt_disk_region(forensic_lba, 8, key, sizeof(key) - 1);
//     printf("Done!\n");

//     // Verify that the signature is readable again
//     printf("Searching for signature in decrypted data... ");
//     result = forensic_scan_for_signature(forensic_lba, 8,
//                                          sig_bytes, strlen(signature),
//                                          &found_lba);

//     if (result >= 0)
//     {
//         printf("Found at LBA %u, offset %d (success!)\n", found_lba, result);
//     }
//     else
//     {
//         printf("Not found (unexpected - decryption failed)\n");
//     }

//     // Clean up
//     memory_free(test_data);
//     printf("==== Forensics Demo Complete ====\n");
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
    // This should work even if VGA/printf doesn't
    const char* debug_msg = "KERNEL STARTED\n";
    for (int i = 0; debug_msg[i] != '\0'; i++) {
        // Wait for transmit ready
        while (!(inb(0x3F8 + 5) & 0x20));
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
    printf("OS-2025-kudos Kernel Boot Process\n");
    printf("==================================\n");
    printf("Step 1: Display initialized\n");
    
    // Write debug messages to serial port throughout boot process
    const char* debug_step1 = "STEP 1: GDT\n";
    for (int i = 0; debug_step1[i] != '\0'; i++) {
        while (!(inb(0x3F8 + 5) & 0x20));
        outb(0x3F8, debug_step1[i]);
    }
    
    // Initialize GDT (should already be done but let's be sure)
    printf("Step 2: Setting up GDT...\n");
    load_gdt(&_gdt_gdtr);
    printf("Step 3: GDT loaded successfully\n");
    
    const char* debug_step2 = "STEP 2: IDT\n";
    for (int i = 0; debug_step2[i] != '\0'; i++) {
        while (!(inb(0x3F8 + 5) & 0x20));
        outb(0x3F8, debug_step2[i]);
    }
    
    // Initialize IDT for interrupts
    printf("Step 4: Setting up IDT...\n");
    idt_initialize();
    pic_remap();
    activate_keyboard_interrupt();
    printf("Step 5: IDT and interrupts initialized\n");
    
    // Initialize keyboard mutex before enabling interrupts
    printf("Step 5.5: Initializing keyboard mutex...\n");
    mutex_init(&keyboard_mutex, "keyboard");
    printf("Step 5.5: Keyboard mutex initialized\n");
    
    const char* debug_step3 = "STEP 3: MEMORY\n";
    for (int i = 0; debug_step3[i] != '\0'; i++) {
        while (!(inb(0x3F8 + 5) & 0x20));
        outb(0x3F8, debug_step3[i]);
    }
    
    // Initialize memory management
    printf("Step 6: Initializing memory management...\n");
    if (!mem_ready) {
        memory_init(memory_map, sizeof(memory_map) / sizeof(memory_map[0]));
        mem_ready = true;
    }
    printf("Step 7: Memory management ready\n");
    
    const char* debug_step4 = "STEP 4: PROCESS\n";
    for (int i = 0; debug_step4[i] != '\0'; i++) {
        while (!(inb(0x3F8 + 5) & 0x20));
        outb(0x3F8, debug_step4[i]);
    }
    
    // Initialize process management
    printf("Step 8: Initializing process management...\n");
    process_init();
    printf("Step 9: Process management ready\n");
    
    // Initialize scheduler
    printf("Step 9.5: Initializing scheduler...\n");
    scheduler_init();
    printf("Step 9.5: Scheduler ready\n");
    
    const char* debug_step5 = "STEP 5: SYSCALL\n";
    for (int i = 0; debug_step5[i] != '\0'; i++) {
        while (!(inb(0x3F8 + 5) & 0x20));
        outb(0x3F8, debug_step5[i]);
    }
    
    // Initialize syscall interface
    printf("Step 10: Initializing syscall interface...\n");
    syscall_init();
    printf("Step 11: Syscall interface ready\n");
    
    printf("\n=== KERNEL BOOT SUCCESSFUL ===\n");
    
    const char* debug_logo = "DISPLAYING LOGO\n";
    for (int i = 0; debug_logo[i] != '\0'; i++) {
        while (!(inb(0x3F8 + 5) & 0x20));
        outb(0x3F8, debug_logo[i]);
    }
    
    // Clear screen and display the fancy ASCII logo
    framebuffer_clear();
    clear_display();
    
    // Display the kudOS ASCII logo
    printf("                                      ,----..               \n");
    printf("      ,-.                            /   /   \\   .--.--.    \n");
    printf("  ,--/ /|                    ,---,  /   .     : /  /    '.  \n");
    printf(",--. :/ |          ,--,    ,---.'| .   /   ;.  \\  :  /`. /  \n");
    printf(":  : ' /         ,'_ /|    |   | :.   ;   /  ` ;  |  |--`   \n");
    printf("|  '  /     .--. |  | :    |   | |;   |  ; \\ ; |  :  ;_     \n");
    printf("'  |  :   ,'_ /| :  . |  ,--.__| ||   :  | ; | '\\  \\    `.  \n");
    printf("|  |   \\  |  ' | |  . . /   ,'   |.   |  ' ' ' : `----.   \\ \n");
    printf("'  : |. \\ |  | ' |  | |.   '  /  |'   ;  \\; /  | __ \\  \\  | \n");
    printf("|  | ' \\ \\:  | : ;  ; |'   ; |:  | \\   \\  ',  / /  /`--'  / \n");
    printf("'  : |--' '  :  `--'   \\   | '/  '  ;   :    / '--'.     /  \n");
    printf(";  |,'    :  ,      .-./   :    :|   \\   \\ .'    `--'---'   \n");
    printf("'--'       `--`----'    \\   \\  /      `---`                 \n");
    printf("                         `----'                             \n");
    printf("\n");
    printf("                    Welcome to OS-2025-kudos!\n");
    printf("              A modern operating system with syscall support\n");
    printf("\n");
    printf("Press any key to continue to syscall testing...\n");

    // Set up keyboard interrupt for logo interaction
    set_interrupt_gate(0x21, keyboard_isr_asm, 0);
    __asm__ volatile("sti");

    const char* debug_wait = "WAITING FOR KEYPRESS\n";
    for (int i = 0; debug_wait[i] != '\0'; i++) {
        while (!(inb(0x3F8 + 5) & 0x20));
        outb(0x3F8, debug_wait[i]);
    }

    // Wait for a keypress (logo_display_active will be changed by keyboard interrupt)
    while (logo_display_active) {
        __asm__ volatile("hlt");
    }

    const char* debug_syscall = "STARTING SYSCALL TESTS\n";
    for (int i = 0; debug_syscall[i] != '\0'; i++) {
        while (!(inb(0x3F8 + 5) & 0x20));
        outb(0x3F8, debug_syscall[i]);
    }
    
    // Clear screen and start syscall testing
    framebuffer_clear();
    clear_display();
    
    // Now test syscall interface
    launch_user_shell();
}
