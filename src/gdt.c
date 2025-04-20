// #include "header/cpu/gdt.h"

// /**
//  * global_descriptor_table, predefined GDT.
//  * Initial SegmentDescriptor already set properly according to Intel Manual & OSDev.
//  * Table entry : [{Null Descriptor}, {Kernel Code}, {Kernel Data (variable, etc)}, ...].
//  */
// struct GlobalDescriptorTable global_descriptor_table = {
//     .table = {
//         {
//             // TODO : Implement
//         },
//         {
//             // TODO : Implement
//         },
//         {
//             // TODO : Implement
//         }
//     }
// };

// /**
//  * _gdt_gdtr, predefined system GDTR.
//  * GDT pointed by this variable is already set to point global_descriptor_table above.
//  * From: https://wiki.osdev.org/Global_Descriptor_Table, GDTR.size is GDT size minus 1.
//  */
// struct GDTR _gdt_gdtr = {
//     // TODO : Implement, this GDTR will point to global_descriptor_table.
//     //        Use sizeof operator
// };

#include "header/cpu/gdt.h"

/**
 * global_descriptor_table, predefined GDT.
 * Initial SegmentDescriptor already set properly according to Intel Manual & OSDev.
 */
struct GlobalDescriptorTable global_descriptor_table = {
    .table = {
        // 0. Null Descriptor (harus 0 semua)
        {
            .segment_low = 0,
            .base_low = 0,
            .base_mid = 0,
            .type_bit = 0,
            .non_system = 0,
            .privilege = 0,
            .present = 0,
            .segment_high = 0,
            .available = 0,
            .long_mode = 0,
            .default_op_size = 0,
            .granularity = 0,
            .base_high = 0,
        },
        // 1. Kernel Code Segment
        {
            .segment_low = 0xFFFF,
            .base_low = 0x0000,
            .base_mid = 0x00,
            .type_bit = 0xA, // Code, readable, non-conforming
            .non_system = 1, // Code/Data segment
            .privilege = 0,  // Ring 0 (kernel)
            .present = 1,    // Segment present
            .segment_high = 0xF,
            .available = 0,
            .long_mode = 0,
            .default_op_size = 1, // 32-bit segment
            .granularity = 1,     // 4 KB granularity
            .base_high = 0x00},
        // 2. Kernel Data Segment
        {
            .segment_low = 0xFFFF,
            .base_low = 0x0000,
            .base_mid = 0x00,
            .type_bit = 0x2, // Data, writable, expand-up
            .non_system = 1,
            .privilege = 0,
            .present = 1,
            .segment_high = 0xF,
            .available = 0,
            .long_mode = 0,
            .default_op_size = 1, // 32-bit
            .granularity = 1,
            .base_high = 0x00}}};

/**
 * _gdt_gdtr, predefined system GDTR.
 * GDT pointed by this variable is already set to point global_descriptor_table above.
 */
struct GDTR _gdt_gdtr = {
    .size = sizeof(global_descriptor_table.table) - 1,
    .address = &global_descriptor_table.table};
