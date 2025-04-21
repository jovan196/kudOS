#include "header/cpu/gdt.h"

__attribute__((section(".gdt")))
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
    }
};

struct GDTR _gdt_gdtr = {
    .size = sizeof(struct GlobalDescriptorTable) - 1,
    .address = &_gdt
};
