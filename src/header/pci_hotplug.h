#ifndef _PCI_HOTPLUG_H_
#define _PCI_HOTPLUG_H_

#include <stdbool.h>
#include <stdint.h>

void pci_hotplug_init(void);      /* call once during boot            */
void pci_hotplug_poll(void);      /* cheap periodic survey (IRQ-less) */
bool pci_device_present(uint16_t vendor, uint16_t device);

#endif
