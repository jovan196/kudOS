#ifndef MEM_STRUCT_H
#define MEM_STRUCT_H

#include <stdint.h>

// Physical memory map structure
typedef struct {
    uint64_t base_addr;
    uint64_t length;
    uint32_t type;
    uint32_t acpi_ext_attrs;
} __attribute__((packed)) memory_map_entry_t;

#endif