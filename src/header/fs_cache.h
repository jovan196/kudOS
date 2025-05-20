#ifndef _FS_CACHE_H_
#define _FS_CACHE_H_

#include <stdint.h>
#include <stdbool.h>
#include "header/disk.h"      

#define FS_CACHE_SLOT_MAX   64      
#define FS_CACHE_INVALID_LBA 0xFFFFFFFF

struct FSCacheSlot {
    uint32_t          lba;           
    bool              valid;
    bool              dirty;        
    uint32_t          last_used;    
    struct BlockBuffer buf;          
};

void fs_cache_init(void);
void fs_cache_flush(void);
void fs_cache_read (uint32_t lba, struct BlockBuffer *out);
void fs_cache_write(uint32_t lba, const struct BlockBuffer *in);

#endif 
