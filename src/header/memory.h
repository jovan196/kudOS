#ifndef _MEMORY_H_
#define _MEMORY_H_

#include <stdint.h>
#include <stdbool.h>

// Physical memory map structure
typedef struct {
    uint64_t base_addr;
    uint64_t length;
    uint32_t type;
    uint32_t acpi_ext_attrs;
} __attribute__((packed)) memory_map_entry_t;

// Memory types
#define MEMORY_TYPE_USABLE          1
#define MEMORY_TYPE_RESERVED        2
#define MEMORY_TYPE_ACPI_RECLAIMABLE 3
#define MEMORY_TYPE_ACPI_NVS        4
#define MEMORY_TYPE_BAD             5

// Memory management functions
void memory_init(memory_map_entry_t* mmap, uint32_t mmap_entries);
void* memory_alloc(uint32_t size);
void memory_free(void* ptr);
uint64_t memory_get_total();
uint64_t memory_get_used();
uint64_t memory_get_free();

// For debugging
void memory_dump_stats();
extern bool mem_ready;
#endif
