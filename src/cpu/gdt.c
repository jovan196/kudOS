#include "header/cpu/gdt.h"
#include "header/stdlib/string.h"

// Define TSS
tss_t kernel_tss;

__attribute__((aligned(8),section(".gdt")))
struct GlobalDescriptorTable _gdt = {
    .table = {
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
        {
            .segment_low = 0xFFFF,
            .base_low = 0x0000,
            .base_mid = 0x00,
            .type_bit = 0xA,
            .non_system = 1,
            .privilege = 0,
            .present = 1,
            .segment_high = 0xF,
            .available = 0,
            .long_mode = 0,
            .default_op_size = 1,
            .granularity = 1,
            .base_high = 0x00,
        },
        {
            .segment_low = 0xFFFF,
            .base_low = 0x0000,
            .base_mid = 0x00,
            .type_bit = 0x2,
            .non_system = 1,
            .privilege = 0,
            .present = 1,
            .segment_high = 0xF,
            .available = 0,
            .long_mode = 0,
            .default_op_size = 1,
            .granularity = 1,
            .base_high = 0x00,
        },
        // 0x18: User code segment
        {
            .segment_low = 0xFFFF,
            .base_low = 0x0000,
            .base_mid = 0x00,
            .type_bit = 0xA,      // Code, Execute/Read
            .non_system = 1,
            .privilege = 3,       // Ring 3
            .present = 1,
            .segment_high = 0xF,
            .available = 0,
            .long_mode = 0,
            .default_op_size = 1,
            .granularity = 1,
            .base_high = 0x00,
        },
        
        // 0x20: User data segment
        {
            .segment_low = 0xFFFF,
            .base_low = 0x0000,
            .base_mid = 0x00,
            .type_bit = 0x2,      // Data, Read/Write
            .non_system = 1,
            .privilege = 3,       // Ring 3
            .present = 1,
            .segment_high = 0xF,
            .available = 0,
            .long_mode = 0,
            .default_op_size = 1,
            .granularity = 1,
            .base_high = 0x00,
        },
        
        // 0x28: TSS segment (filled in gdt_init)
        {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
    }
};

struct GDTR _gdt_gdtr = {
    .size = sizeof(struct GlobalDescriptorTable) - 1,
    .address = &_gdt
};

// Initialize TSS
void tss_init(uint32_t kernel_stack) {
    memset(&kernel_tss, 0, sizeof(kernel_tss));
    kernel_tss.iomap_base = sizeof(tss_t); // No I/O permissions
    
    kernel_tss.ss0 = GDT_KERNEL_DATA_SEGMENT_SELECTOR;
    kernel_tss.esp0 = kernel_stack;
    kernel_tss.cs = GDT_KERNEL_CODE_SEGMENT_SELECTOR | 3; // RPL=3
    kernel_tss.ss = kernel_tss.ds = kernel_tss.es = 
        kernel_tss.fs = kernel_tss.gs = GDT_KERNEL_DATA_SEGMENT_SELECTOR | 3;
    
    // Set up TSS descriptor in GDT
    uint32_t tss_base = (uint32_t)&kernel_tss;
    uint32_t tss_limit = sizeof(tss_t) - 1;
    
    _gdt.table[5].segment_low = tss_limit & 0xFFFF;
    _gdt.table[5].base_low = tss_base & 0xFFFF;
    _gdt.table[5].base_mid = (tss_base >> 16) & 0xFF;
    _gdt.table[5].type_bit = 0x9;     // TSS (Available)
    _gdt.table[5].non_system = 0;     // System segment
    _gdt.table[5].privilege = 0;      // Ring 0 only
    _gdt.table[5].present = 1;
    _gdt.table[5].segment_high = (tss_limit >> 16) & 0xF;
    _gdt.table[5].available = 0;
    _gdt.table[5].long_mode = 0;
    _gdt.table[5].default_op_size = 0;
    _gdt.table[5].granularity = 0;
    _gdt.table[5].base_high = (tss_base >> 24) & 0xFF;
    
    // Load TSS
    uint16_t sel = GDT_TSS_SEGMENT_SELECTOR;
    __asm__ volatile("ltr %0" : : "r"(sel));
}

void gdt_set_kernel_stack(uint32_t stack) {
    kernel_tss.esp0 = stack;
}