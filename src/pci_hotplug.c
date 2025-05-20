#include "header/pci_hotplug.h"
#include "header/portio.h"     
#define MAX_DEV  32
struct { uint16_t vendor, device; } _seen[MAX_DEV];
static int _seen_count;

void pci_hotplug_init(void) { _seen_count = 0; }

static uint32_t _pci_cfg_read(uint8_t bus, uint8_t slot,
                              uint8_t func, uint8_t off) {
    uint32_t addr = (1U << 31) | (bus << 16) | (slot << 11) |
                    (func << 8) | (off & 0xFC);
    out(0xCF8, addr);
    return in(0xCFC);
}

void pci_hotplug_poll(void) {                          /* very small scan */
    for (uint8_t bus = 0; bus < 1; ++bus)
        for (uint8_t dev = 0; dev < 32; ++dev) {
            uint32_t v = _pci_cfg_read(bus, dev, 0, 0);
            uint16_t ven = v & 0xFFFF, devID = v >> 16;
            if (ven == 0xFFFF) continue;               /* unused slot */
            bool known = false;
            for (int i = 0; i < _seen_count; ++i)
                if (_seen[i].vendor == ven && _seen[i].device == devID)
                    known = true;
            if (!known && _seen_count < MAX_DEV)       /* hot-plug event */
                _seen[_seen_count++] = (typeof(_seen[0])){ven, devID};
        }
}

bool pci_device_present(uint16_t ven, uint16_t dev) {
    for (int i = 0; i < _seen_count; ++i)
        if (_seen[i].vendor == ven && _seen[i].device == dev)
            return true;
    return false;
}
