#ifndef MEMORY_MANAGER_H
#define MEMORY_MANAGER_H

#include <stdint.h>
#include <stddef.h>
#include "cpu/paging.h"

/* Page size = 4 MiB */
#define MM_PAGE_SIZE     0x00400000u

/* Physical region for user frames: [0x00400000 … 0x07FE0000) */
#define MM_PHYS_START    0x00400000u
#define MM_PHYS_END      0x07FE0000u

/* Hitung jumlah frame di region */
#define MM_REGION_FRAMES ((MM_PHYS_END - MM_PHYS_START) / MM_PAGE_SIZE)

/* Alokasi satu 4MiB page ke virt_addr dalam PD */
int paging_allocate_user_page_frame(PageDirectory *pd, uintptr_t virt_addr);

/* Bebaskan mapping pada virt_addr di PD */
int paging_free_user_page_frame(PageDirectory *pd, uintptr_t virt_addr);

/* Cek apakah masih ada minimal n frame bebas */
int paging_allocate_check(size_t n);

#endif /* MEMORY_MANAGER_H */