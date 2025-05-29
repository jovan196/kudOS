#include "header/memory.h"
#include "header/kprintf.h"
#include "header/stdlib/string.h"
#include "header/paging.h"
#include <stddef.h>  
#include <stdint.h> 

// Kernel virtual address base (3GB mark)
#define KERNEL_VIRTUAL_BASE 0xC0000000

// Memory statistics
uint64_t total_memory = 0;
uint64_t used_memory = 0;
uint64_t free_memory = 0;

/* ------------------------------------------------------------------ *
 * FRAME ALLOCATOR (bitmap 1 bit / frame)                             *
 * ------------------------------------------------------------------ */
uint8_t  bitmap[MEMORY_BITMAP_SIZE];
uint32_t bitmap_last = 0;        /* hint pencarian berikutnya   */


// Initializes memory management based on BIOS/bootloader memory map
void memory_init(memory_map_entry_t* mmap, uint32_t mmap_entries)
{
    /* 1. Tandai semua frame sebagai terpakai                           */
    memset(bitmap, 0xFF, sizeof(bitmap));

    /* 2. Buka kunci untuk region USABLE                               */
    for (uint32_t i = 0; i < mmap_entries; ++i) {
        if (mmap[i].type != MEMORY_TYPE_USABLE) continue;

        uint64_t first = mmap[i].base_addr            >> 12;
        uint64_t last  = (mmap[i].base_addr+
                          mmap[i].length-1)           >> 12;
        for (uint64_t f = first; f <= last; ++f)      BIT_CLR(f);

        total_memory += mmap[i].length;
    }

    free_memory = total_memory;
    physmem_init(mmap, mmap_entries);   /* init helper utk frame_alloc */

    kprintf("Memory: %llu MB total\n", total_memory>>20);
}


uint64_t memory_get_total() {
    return total_memory;
}

uint64_t memory_get_used() {
    return used_memory;
}

uint64_t memory_get_free() {
    return free_memory;
}

void memory_dump_stats() {
    kprintf("Memory Statistics:\n");
    kprintf("  Total: %llu bytes (%llu MB)\n", total_memory, total_memory / (1024*1024));
    kprintf("  Used:  %llu bytes (%llu MB)\n", used_memory, used_memory / (1024*1024));
    kprintf("  Free:  %llu bytes (%llu MB)\n", free_memory, free_memory / (1024*1024));
}


/* ------------------------------------------------------------------ *
 * KERNEL HEAP (virtual ≥ 0xD000_0000)                                *
 * ------------------------------------------------------------------ */
static uintptr_t next_heap_vaddr = KERNEL_HEAP_BASE + PAGE_SIZE; /* lewati guard */

void* kmalloc(size_t size)
{
    if (!size) return NULL;

    size_t user_sz   = (size + PAGE_SIZE-1) & ~(PAGE_SIZE-1);
    size_t pages     = (user_sz / PAGE_SIZE) + 2;          /* +2 guard        */
    uintptr_t vaddr  = next_heap_vaddr;
    next_heap_vaddr += pages * PAGE_SIZE;

    /* map tiap halaman; guard page = unmapped                      */
    for (size_t p = 0; p < pages; ++p) {
        uintptr_t v = vaddr + p*PAGE_SIZE;
        if (p==0 || p==pages-1) continue;          /* guard           */

        uint32_t frame = frame_alloc();
        if ((int32_t)frame == -1) return NULL;     /* OOM             */
        paging_map_page(kernel_page_directory,
                        v, frame<<12,
                        PAGE_PRESENT|PAGE_WRITABLE);
        memset((void*)v, 0, PAGE_SIZE);
    }

    /* Simpan size di word sebelum area user utk kfree              */
    ((uint32_t*)vaddr)[1] = pages;
    return (void*)(vaddr + PAGE_SIZE);
}

void kfree(void* ptr)
{
    if (!ptr) return;
    uintptr_t base = ((uintptr_t)ptr & PAGE_ALIGN_MASK) - PAGE_SIZE;

    size_t pages = ((uint32_t*)base)[1];
    for (size_t p = 0; p < pages; ++p) {
        if (p==0 || p==pages-1) { paging_unmap_page(kernel_page_directory,
                                                    base + p*PAGE_SIZE);
                                   continue; }

        uint32_t phys = paging_get_physical_address(kernel_page_directory,
                                                 base + p*PAGE_SIZE);
        paging_unmap_page(kernel_page_directory, base + p*PAGE_SIZE);
        frame_free(phys>>12);
    }
}