#include "header/memory_manager.h"
#include "header/stdlib/string.h"

static uint8_t mm_bitmap[MM_REGION_FRAMES/8 + 1];

/* helpers */
static inline void bit_set(size_t i)   { mm_bitmap[i>>3] |=  (1<<(i&7)); }
static inline void bit_clear(size_t i) { mm_bitmap[i>>3] &= ~(1<<(i&7)); }
static inline int  bit_test(size_t i)  { return mm_bitmap[i>>3] &   (1<<(i&7)); }

/* Cari first‐fit run sepanjang n frames, kembalikan index awal atau –1 */
static int find_run(size_t n) {
    size_t run = 0;
    for (size_t i = 0; i < MM_REGION_FRAMES; ++i) {
        if (!bit_test(i)) {
            if (++run == n) return i+1-n;
        } else {
            run = 0;
        }
    }
    return -1;
}

int paging_allocate_check(size_t n) {
    return find_run(n) >= 0;
}

int paging_allocate_user_page_frame(PageDirectory *pd, uintptr_t virt_addr) {
    size_t idx = find_run(1);
    if (idx == (size_t)-1) return -1;
    bit_set(idx);

    /* mapping: gunakan PageDirectoryEntry langsung */
    uint32_t pdx = (virt_addr >> 22) & 0x3FFu;
    pd->entries[pdx].present   = 1;
    pd->entries[pdx].rw        = 1;
    pd->entries[pdx].user      = 1;
    pd->entries[pdx].page_size = 1;
    /* frame#: physical>>22 = (MM_PHYS_START >>22) + idx */
    pd->entries[pdx].page_frame = (MM_PHYS_START >>22) + idx;
    return 0;
}

int paging_free_user_page_frame(PageDirectory *pd, uintptr_t virt_addr) {
    uint32_t pdx = (virt_addr >> 22) & 0x3FFu;
    if (!pd->entries[pdx].present) return -1;
    /* hitung index dari page_frame */
    size_t idx = pd->entries[pdx].page_frame - (MM_PHYS_START >>22);
    bit_clear(idx);

    /* clear PDE */
    memset(&pd->entries[pdx], 0, sizeof(PageDirectoryEntry));
    return 0;
}