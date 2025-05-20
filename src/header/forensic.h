#ifndef _FORENSIC_H_
#define _FORENSIC_H_

#include <stddef.h>
#include <stdint.h>

int  forensic_dump_memory(const void *start, size_t bytes,
                          uint32_t first_lba);
void forensic_crc32(const void *buf, size_t len, uint32_t *crc);

#endif
