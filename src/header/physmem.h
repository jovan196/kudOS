#ifndef PHYSMEM_H
#define PHYSMEM_H
#include <stdint.h>

// Memory types
#define MEMORY_TYPE_USABLE          1
#define MEMORY_TYPE_RESERVED        2
#define MEMORY_TYPE_ACPI_RECLAIMABLE 3
#define MEMORY_TYPE_ACPI_NVS        4
#define MEMORY_TYPE_BAD             5

#define BIT_SET(i)   (bitmap[(i)>>3] |=  (1<<((i)&7)))
#define BIT_CLR(i)   (bitmap[(i)>>3] &= ~(1<<((i)&7)))
#define BIT_GET(i)   (bitmap[(i)>>3] &   (1<<((i)&7)))

#define MEMORY_BITMAP_SIZE 131072

extern uint32_t bitmap_last;

void      physmem_init(memory_map_entry_t* mmap, uint32_t entries);
uint32_t  frame_alloc(void);          /* return frame # (×4096 = paddr)  */
void      frame_free(uint32_t frame);
#endif