#ifndef _MEMORY_H_
#define _MEMORY_H_

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "mem_struct.h"
#include "physmem.h"

extern uint32_t bitmap_last;

// Memory management functions
void* kmalloc(size_t size);          /* guard-page di kedua sisi        */
void  kfree(void* ptr);
void memory_init(memory_map_entry_t* mmap, uint32_t mmap_entries);
uint64_t memory_get_total();
uint64_t memory_get_used();
uint64_t memory_get_free();

// For debugging
void memory_dump_stats();
extern bool mem_ready;

#endif
