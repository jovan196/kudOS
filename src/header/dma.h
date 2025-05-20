#ifndef _DMA_H_
#define _DMA_H_

#include <stdint.h>
void dma_memcpy(void *dst, const void *src, uint32_t byte_cnt);

#endif
