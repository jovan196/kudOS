#include "header/fs_cache.h"
#include "header/disk.h"
#include "header/stdlib/string.h"


static struct FSCacheSlot _slots[FS_CACHE_SLOT_MAX];
static uint32_t           _clock;               /* monotonically increasing */

static int _find(uint32_t lba) {
    for (int i = 0; i < FS_CACHE_SLOT_MAX; ++i)
        if (_slots[i].valid && _slots[i].lba == lba)
            return i;
    return -1;
}

static int _victim(void) {                      /* least-recently-used */
    int vic = 0;
    for (int i = 1; i < FS_CACHE_SLOT_MAX; ++i)
        if (!_slots[i].valid || _slots[i].last_used < _slots[vic].last_used)
            vic = i;
    if (_slots[vic].dirty)                      /* write-back before reuse */
        (void)write_blocks(&_slots[vic].buf, _slots[vic].lba, 1);
    return vic;
}

void fs_cache_init(void) {
    for (int i = 0; i < FS_CACHE_SLOT_MAX; ++i) {
        _slots[i].valid = false;
        _slots[i].dirty = false;
        _slots[i].lba   = FS_CACHE_INVALID_LBA;
    }
    _clock = 0;
}

void fs_cache_flush(void) {
    for (int i = 0; i < FS_CACHE_SLOT_MAX; ++i)
        if (_slots[i].valid && _slots[i].dirty) {
            (void)write_blocks(&_slots[i].buf, _slots[i].lba, 1);
            _slots[i].dirty = false;
        }
}

void fs_cache_read(uint32_t lba, struct BlockBuffer *out) {
    int idx = _find(lba);
    if (idx < 0) {                              /* miss – load from disk */
        idx = _victim();
        (void)read_blocks(&_slots[idx].buf, lba, 1);
        _slots[idx].lba   = lba;
        _slots[idx].valid = true;
        _slots[idx].dirty = false;
    }
    _slots[idx].last_used = ++_clock;
    memcpy(out->buf, _slots[idx].buf.buf, BLOCK_SIZE);
}

void fs_cache_write(uint32_t lba, const struct BlockBuffer *in) {
    int idx = _find(lba);
    if (idx < 0) {                              /* allocate a slot */
        idx = _victim();
        _slots[idx].lba   = lba;
        _slots[idx].valid = true;
    }
    memcpy(_slots[idx].buf.buf, in->buf, BLOCK_SIZE);
    _slots[idx].dirty     = true;
    _slots[idx].last_used = ++_clock;
}
