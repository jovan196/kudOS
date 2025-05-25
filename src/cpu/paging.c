#include "header/cpu/paging.h"

/* Alamat base fisik & virtual kernel sesuai linker.ld */
#define KERNEL_PHYS_BASE   0x00100000u
#define KERNEL_VIRT_BASE   0xC0100000u
#define PDX(a)            (((a) >> 22) & 0x3FFu)

/* Page‐Directory aligned 4 KiB, diexport sebagai symbol _paging_kernel_page_directory */
__attribute__((aligned(4096)))
PageDirectory _paging_kernel_page_directory = {
    .entries = {
        /* entri bootstrap identity‐map 0–4 MiB */
        [0] = {
            .present    = 1,
            .rw         = 1,
            .user       = 0,
            .page_size  = 1,
            .page_frame = 0
        },
        /* entri higher‐half: virtual→fisik */
        [ PDX(KERNEL_VIRT_BASE) ] = {
            .present    = 1,
            .rw         = 1,
            .user       = 0,
            .page_size  = 1,
            .page_frame = (KERNEL_PHYS_BASE >> 22)
        }
    }
};