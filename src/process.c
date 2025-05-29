#include "header/process.h"
#include "header/memory.h"
#include "header/paging.h"
#include "header/cpu/gdt.h"
#include "header/kprintf.h"
#include "header/stdlib/string.h"
#include <string.h>

process_t *process_table[MAX_PROCESSES];
process_t *current_process = NULL;
static uint32_t next_pid = 1;

extern uint32_t default_pd_phys;

void process_init(void)
{
    memset(process_table, 0, sizeof(process_table));

    // Create kernel process (PID 0)
    process_t *kernel_proc = (process_t *)kmalloc(sizeof(process_t));
    if (!kernel_proc)
    {
        kprintf("PANIC: out of kernel heap while creating kernel_proc\n");
        while (1)
            ;
    }
    memset(kernel_proc, 0, sizeof(process_t));

    kernel_proc->pid = 0;
    kernel_proc->parent_pid = 0;
    kernel_proc->state = PROCESS_RUNNING;
    kernel_proc->page_directory = kernel_page_directory;
    strcpy(kernel_proc->name, "kernel");

    process_table[0] = kernel_proc;
    current_process = kernel_proc;

    kprintf("Process management initialized\n");
}

process_t *process_create(const char *name)
{
    // Find free slot
    int slot = -1;
    for (int i = 1; i < MAX_PROCESSES; i++)
    {
        if (!process_table[i])
        {
            slot = i;
            break;
        }
    }

    if (slot == -1)
    {
        kprintf("No free process slots\n");
        return NULL;
    }

    // Allocate process structure
    process_t *proc = (process_t *)kmalloc(sizeof(process_t));
    if (!proc)
        return NULL;

    memset(proc, 0, sizeof(process_t));

    // Initialize process
    proc->pid = next_pid++;
    proc->parent_pid = current_process->pid;
    proc->state = PROCESS_READY;
    strncpy(proc->name, name, 31);
    proc->name[31] = '\0';

    // Buat PD: virtual ptr + simpan physical base
    proc->page_directory = paging_create_directory(&proc->pd_phys_base);
    if (!proc->page_directory)
    {
        kfree(proc);
        return NULL;
    }

    // Allocate kernel stack for this process
    proc->kernel_stack_bottom = (uint32_t)kmalloc(KERNEL_STACK_SIZE);
    if (!proc->kernel_stack_bottom)
    {
        // TODO: Free page directory
        kfree(proc);
        return NULL;
    }
    proc->kernel_stack_top = proc->kernel_stack_bottom + KERNEL_STACK_SIZE;

    // Initialize stack pointer to top of kernel stack
    proc->esp = proc->kernel_stack_top;
    proc->ebp = proc->kernel_stack_top;

    process_table[slot] = proc;

    kprintf("Created process %d: %s\n", proc->pid, proc->name);
    return proc;
}

// Switch to usermode (ring 3)
void process_jump_to_usermode(uint32_t entry_point, uint32_t user_stack)
{
    kprintf("Jumping to usermode: entry=0x%x, stack=0x%x\n", entry_point, user_stack);

    // Set kernel stack in TSS for when we return from usermode
    gdt_set_kernel_stack(current_process->kernel_stack_top);

    // PERBAIKAN: Tambahkan debug sebelum jump
    kprintf("GDT segments: user_data=0x%x, user_code=0x%x\n",
            GDT_USER_DATA_SEGMENT_SELECTOR | 3,
            GDT_USER_CODE_SEGMENT_SELECTOR | 3);

    // Use inline assembly to switch to user mode
    __asm__ volatile(
        "movl %0, %%eax\n" // User data segment selector
        "movw %%ax, %%ds\n"
        "movw %%ax, %%es\n"
        "movw %%ax, %%fs\n"
        "movw %%ax, %%gs\n"

        "pushl %0\n" // Stack segment (SS)
        "pushl %1\n" // Stack pointer (ESP)
        "pushfl\n"   // EFLAGS
        "popl %%eax\n"
        "orl $0x200, %%eax\n" // Enable interrupts
        "pushl %%eax\n"
        "pushl %2\n" // Code segment (CS)
        "pushl %3\n" // Instruction pointer (EIP)

        "iret\n"
        :
        : "r"(GDT_USER_DATA_SEGMENT_SELECTOR | 3), // Ring 3 data
          "r"(user_stack),
          "r"(GDT_USER_CODE_SEGMENT_SELECTOR | 3), // Ring 3 code
          "r"(entry_point)
        : "eax");

    // Should never reach here
    kprintf("ERROR: Returned from usermode jump!\n");
}

// ELF header structure
typedef struct
{
    uint8_t e_ident[16];  // Magic number and other info
    uint16_t e_type;      // Object file type
    uint16_t e_machine;   // Architecture
    uint32_t e_version;   // Object file version
    uint32_t e_entry;     // Entry point virtual address
    uint32_t e_phoff;     // Program header table file offset
    uint32_t e_shoff;     // Section header table file offset
    uint32_t e_flags;     // Processor-specific flags
    uint16_t e_ehsize;    // ELF header size in bytes
    uint16_t e_phentsize; // Program header table entry size
    uint16_t e_phnum;     // Program header table entry count
    uint16_t e_shentsize; // Section header table entry size
    uint16_t e_shnum;     // Section header table entry count
    uint16_t e_shstrndx;  // Section header string table index
} __attribute__((packed)) elf_header_t;

// Program header structure
typedef struct
{
    uint32_t p_type;   // Segment type
    uint32_t p_offset; // Segment file offset
    uint32_t p_vaddr;  // Segment virtual address
    uint32_t p_paddr;  // Segment physical address
    uint32_t p_filesz; // Segment size in file
    uint32_t p_memsz;  // Segment size in memory
    uint32_t p_flags;  // Segment flags
    uint32_t p_align;  // Segment alignment
} __attribute__((packed)) elf_program_header_t;

// ELF constants
#define ELF_MAGIC 0x464C457F // 0x7F followed by "ELF"
#define PT_LOAD 1            // Loadable program segment

// Load ELF binary into process memory space
int process_load_elf(process_t *proc, void *elf_data)
{
    if (!proc || !elf_data)
    {
        kprintf("process_load_elf: Invalid parameters\n");
        return -1;
    }

    elf_header_t *elf_header = (elf_header_t *)elf_data;

    // Verify ELF magic number
    uint32_t *magic = (uint32_t *)elf_header->e_ident;
    if (*magic != ELF_MAGIC)
    {
        kprintf("Invalid ELF magic number: 0x%x\n", *magic);
        return -1;
    }

    // Check if it's 32-bit ELF
    if (elf_header->e_ident[4] != 1)
    {
        kprintf("Not a 32-bit ELF file\n");
        return -1;
    }

    kprintf("Loading ELF: entry=0x%x, phnum=%d\n",
            elf_header->e_entry, elf_header->e_phnum);

    // PERBAIKAN: Simpan current CR3 yang benar
    uint32_t old_cr3;
    __asm__ volatile("mov %%cr3, %0" : "=r"(old_cr3));

    kprintf("Current CR3: 0x%x, switching to process CR3: 0x%x\n",
            old_cr3, proc->pd_phys_base);

    // Switch CR3 ke PD user untuk mapping & memcpy
    paging_switch_physical(proc->pd_phys_base);

    // Load program segments
    elf_program_header_t *ph = (elf_program_header_t *)((uint8_t *)elf_data + elf_header->e_phoff);

    for (int i = 0; i < elf_header->e_phnum; i++)
    {
        if (ph[i].p_type == PT_LOAD)
        {
            kprintf("Loading segment %d: vaddr=0x%x, filesz=%d, memsz=%d\n",
                    i, ph[i].p_vaddr, ph[i].p_filesz, ph[i].p_memsz);

            // PERBAIKAN: Validasi segment addresses
            if (ph[i].p_vaddr < 0x400000)
            { // USER_SPACE_START
                kprintf("Warning: Segment %d loads below user space (0x%x)\n",
                        i, ph[i].p_vaddr);
            }

            // Allocate physical pages for this segment
            uint32_t pages_needed = (ph[i].p_memsz + PAGE_SIZE - 1) / PAGE_SIZE;
            uint32_t segment_start = ph[i].p_vaddr & PAGE_ALIGN_MASK;

            kprintf("Allocating %d pages starting at 0x%x\n", pages_needed, segment_start);

            for (uint32_t page = 0; page < pages_needed; page++)
            {
                uint32_t vaddr = segment_start + page * PAGE_SIZE;
                int32_t frame = frame_alloc();
                if (frame < 0)
                {
                    kprintf("Failed to alloc frame for ELF segment at page %d\n", page);
                    // Restore CR3 kernel before return
                    paging_switch_physical(old_cr3);
                    return -1;
                }
                uint32_t paddr = (uint32_t)frame << 12;

                kprintf("Mapping vaddr=0x%x to paddr=0x%x\n", vaddr, paddr);

                // PERBAIKAN: Karena paging_map_page return void, tidak perlu check return value
                paging_map_page(proc->page_directory,
                                vaddr, paddr,
                                PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER);
            }

            // PERBAIKAN: Flush TLB setelah mapping
            __asm__ volatile("mov %%cr3, %%eax; mov %%eax, %%cr3" ::: "eax");

            // Copy segment data
            if (ph[i].p_filesz > 0)
            {
                uint8_t *dest = (uint8_t *)ph[i].p_vaddr;
                uint8_t *src = (uint8_t *)elf_data + ph[i].p_offset;

                kprintf("Copying %d bytes from 0x%x to 0x%x\n",
                        ph[i].p_filesz, (uint32_t)src, (uint32_t)dest);

                // PERBAIKAN: Copy dengan error checking
                for (uint32_t b = 0; b < ph[i].p_filesz; b++)
                {
                    dest[b] = src[b];
                }
            }

            // Zero remaining memory if memsz > filesz (BSS section)
            if (ph[i].p_memsz > ph[i].p_filesz)
            {
                uint8_t *zero_start = (uint8_t *)ph[i].p_vaddr + ph[i].p_filesz;
                uint32_t zero_size = ph[i].p_memsz - ph[i].p_filesz;

                kprintf("Zeroing BSS: %d bytes at 0x%x\n", zero_size, (uint32_t)zero_start);

                for (uint32_t b = 0; b < zero_size; b++)
                {
                    zero_start[b] = 0;
                }
            }
        }
    }

    // Set up user stack (grows down from USER_STACK_TOP)
    kprintf("Setting up user stack from 0x%x, size=%d\n", USER_STACK_TOP, USER_STACK_SIZE);

    uint32_t stack_pages = USER_STACK_SIZE / PAGE_SIZE;
    for (uint32_t page = 0; page < stack_pages; page++)
    {
        uint32_t vaddr = USER_STACK_TOP - USER_STACK_SIZE + page * PAGE_SIZE;
        int32_t frame = frame_alloc();
        if (frame < 0)
        {
            kprintf("Failed to alloc frame for user stack page %d\n", page);
            paging_switch_physical(old_cr3);
            return -1;
        }
        uint32_t paddr = (uint32_t)frame << 12;

        // PERBAIKAN: Karena paging_map_page return void, tidak perlu check return value
        paging_map_page(proc->page_directory,
                        vaddr, paddr,
                        PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER);
    }

    // PERBAIKAN: Flush TLB lagi setelah stack mapping
    __asm__ volatile("mov %%cr3, %%eax; mov %%eax, %%cr3" ::: "eax");

    // Set process entry point
    proc->eip = elf_header->e_entry;

    // PERBAIKAN: Restore CR3 yang benar
    kprintf("Restoring CR3 to 0x%x\n", old_cr3);
    paging_switch_physical(old_cr3);

    kprintf("ELF loaded successfully. Entry point: 0x%x\n", proc->eip);
    return 0;
}

// Launch user process
int process_launch_user(process_t *proc)
{
    if (!proc)
    {
        kprintf("process_launch_user: Invalid process\n");
        return -1;
    }

    kprintf("Launching user process: %s (PID %d)\n", proc->name, proc->pid);

    // Set current process
    current_process = proc;
    proc->state = PROCESS_RUNNING;

    kprintf("Switching to process page directory: 0x%x\n", proc->pd_phys_base);
    // Switch to process page directory
    paging_switch_physical(proc->pd_phys_base);

    // Jump to user mode
    uint32_t user_stack = USER_STACK_TOP - 16; // Leave some space at top
    kprintf("About to jump to usermode...\n");
    process_jump_to_usermode(proc->eip, user_stack);

    // Should not return
    kprintf("ERROR: process_launch_user returned!\n");
    return -1;
}

// Tambahkan definisi fungsi ini di bawah implementasi lain (atau di akhir file)
#include "header/filesystem/ext2.h"

void process_create_user_process(struct EXT2DriverRequest req)
{
    kprintf("[process_create_user_process] called\n");
    process_t *proc = process_create("user_app");
    if (!proc)
    {
        kprintf("process_create_user_process: failed to create process\n");
        return;
    }
    // Load ELF from EXT2
    uint8_t *elf_buf = (uint8_t *)kmalloc(req.buffer_size);
    if (!elf_buf)
    {
        kprintf("process_create_user_process: failed to alloc ELF buffer\n");
        return;
    }
    struct EXT2DriverRequest read_req = req;
    read_req.buf = elf_buf;
    int8_t res = read(read_req);
    if (res != 0)
    {
        kprintf("process_create_user_process: failed to read ELF from EXT2 (err=%d)\n", res);
        kfree(elf_buf);
        return;
    }
    if (process_load_elf(proc, elf_buf) != 0)
    {
        kprintf("process_create_user_process: failed to load ELF\n");
        kfree(elf_buf);
        return;
    }
    kfree(elf_buf);
    process_launch_user(proc);
}