#ifndef PAGING_H
#define PAGING_H

#include <stdint.h>

/* Flags di Page Directory Entry (PDE) untuk 4 MiB pages */
typedef enum {
    PDE_PRESENT    = 1u << 0,  /* bit 0: present */
    PDE_RW         = 1u << 1,  /* bit 1: read/write */
    PDE_USER       = 1u << 2,  /* bit 2: user/supervisor */
    PDE_PWT        = 1u << 3,  /* bit 3: page-level write-through */
    PDE_PCD        = 1u << 4,  /* bit 4: page-level cache disable */
    PDE_ACCESSED   = 1u << 5,  /* bit 5: accessed */
    PDE_DIRTY      = 1u << 6,  /* bit 6: dirty (ignored for PDE) */
    PDE_PAGE_SIZE  = 1u << 7,  /* bit 7: page size (1 = 4 MiB) */
    PDE_GLOBAL     = 1u << 8,  /* bit 8: global page */
    PDE_AVAIL0     = 1u << 9,  /* bit 9: available to OS */
    PDE_AVAIL1     = 1u << 10, /* bit 10: available to OS */
    PDE_AVAIL2     = 1u << 11, /* bit 11: available to OS */
    PDE_PAT        = 1u << 12  /* bit 12: PAT */
    /* bits 13–21 reserved, bits 22–31 page frame base >> 22 */
} PageDirectoryEntryFlag;

/* Single PDE for 4 MiB page */
typedef struct __attribute__((packed)) {
    uint32_t present     : 1;  /* bit 0 */
    uint32_t rw          : 1;  /* bit 1 */
    uint32_t user        : 1;  /* bit 2 */
    uint32_t pwt         : 1;  /* bit 3 */
    uint32_t pcd         : 1;  /* bit 4 */
    uint32_t accessed    : 1;  /* bit 5 */
    uint32_t dirty       : 1;  /* bit 6 */
    uint32_t page_size   : 1;  /* bit 7 */
    uint32_t global      : 1;  /* bit 8 */
    uint32_t available   : 3;  /* bits 9–11 */
    uint32_t pat         : 1;  /* bit 12 */
    uint32_t reserved    : 9;  /* bits 13–21 */
    uint32_t page_frame  :10;  /* bits 22–31 */
} PageDirectoryEntry;

/* Page Directory: 1024 entri, aligned 4 KiB */
typedef struct __attribute__((aligned(4096))) {
    PageDirectoryEntry entries[1024];
} PageDirectory;

#endif