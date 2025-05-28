#include "header/mem_struct.h"
#include "header/physmem.h"

/* bitmap & stats di-export dari memory.c */
extern uint8_t  bitmap[];
extern uint64_t free_memory, used_memory, total_memory;

static uint32_t bitmap_size_frames = MEMORY_BITMAP_SIZE * 8;

void physmem_init(memory_map_entry_t* m, uint32_t e) {
    (void)m; (void)e;
    /* nothing extra for now — kept for future NUMA handling */
}

/* cari bit 0 mulai bitmap_last (simple first-fit) */
uint32_t frame_alloc(void)
{
    for (uint32_t i = bitmap_last; i < bitmap_size_frames; ++i) {
        if (!BIT_GET(i)) {
            BIT_SET(i);
            bitmap_last = i;
            free_memory -= 4096;
            used_memory += 4096;
            return i;                       /* frame number              */
        }
    }
    return (uint32_t)-1;                    /* OOM                       */
}

void frame_free(uint32_t frame)
{
    if (!BIT_GET(frame)) return;            /* double-free? ignore       */
    BIT_CLR(frame);
    free_memory += 4096;
    used_memory -= 4096;
}
