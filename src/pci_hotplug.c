#include "header/pci_hotplug.h"
#include "header/portio.h"
#include "header/kprintf.h"
#include "header/stdlib/string.h"     

// Global device tracking
pci_device_info_t _devices[PCI_MAX_DEVICES];
int _device_count;
static bool _initial_scan_done = false;

// Class code to descriptive name mapping
static const char* _pci_class_names[] = {
    "Unclassified",
    "Mass Storage Controller",
    "Network Controller",
    "Display Controller",
    "Multimedia Device",
    "Memory Controller",
    "Bridge Device",
    "Simple Communication Controller",
    "Base System Peripheral",
    "Input Device",
    "Docking Station",
    "Processor",
    "Serial Bus Controller",
    "Wireless Controller",
    "Intelligent I/O Controller",
    "Satellite Communication Controller",
    "Encryption/Decryption Controller",
    "Data Acquisition and Signal Processing Controller",
    "Reserved"
};

/**
 * Print formatted device info
 */
void print_pci_device(pci_device_info_t* device) {
    kprintf("  PCI 0x%x:0x%x.%x: Vendor=%04x Device=%04x Class=0x%x Subclass=0x%x\n", 
           device->bus, device->device, device->function,
           device->vendor_id, device->device_id,
           device->class_code, device->subclass_code);
}

/**
 * Initialize PCI subsystem
 */
void pci_hotplug_init(void) { 
    _device_count = 0;
    _initial_scan_done = false;
    kprintf("PCI hotplug subsystem initialized\n");
}

/**
 * Read from PCI configuration space
 */
uint32_t pci_read_config(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset) {
    uint32_t address = (1U << 31) | (bus << 16) | (device << 11) |
                      (function << 8) | (offset & 0xFC);
    out(0xCF8, address);
    return in(0xCFC);
}

/**
 * Write to PCI configuration space
 */
void pci_write_config(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset, uint32_t value) {
    uint32_t address = (1U << 31) | (bus << 16) | (device << 11) |
                      (function << 8) | (offset & 0xFC);
    out(0xCF8, address);
    out(0xCFC, value);
}

/**
 * Get vendor ID for a PCI device
 */
uint16_t pci_get_vendor(uint8_t bus, uint8_t device, uint8_t function) {
    return pci_read_config(bus, device, function, PCI_CONFIG_VENDOR_ID) & 0xFFFF;
}

/**
 * Get device ID for a PCI device
 */
uint16_t pci_get_device_id(uint8_t bus, uint8_t device, uint8_t function) {
    return (pci_read_config(bus, device, function, PCI_CONFIG_VENDOR_ID) >> 16) & 0xFFFF;
}

/**
 * Get class code for a PCI device
 */
uint8_t pci_get_class(uint8_t bus, uint8_t device, uint8_t function) {
    return (pci_read_config(bus, device, function, PCI_CONFIG_CLASS) >> 24) & 0xFF;
}

/**
 * Get subclass code for a PCI device
 */
uint8_t pci_get_subclass(uint8_t bus, uint8_t device, uint8_t function) {
    return (pci_read_config(bus, device, function, PCI_CONFIG_SUBCLASS) >> 16) & 0xFF;
}

/**
 * Get programming interface for a PCI device
 */
uint8_t pci_get_prog_if(uint8_t bus, uint8_t device, uint8_t function) {
    return (pci_read_config(bus, device, function, PCI_CONFIG_PROG_IF) >> 8) & 0xFF;
}

/**
 * Get revision ID for a PCI device
 */
uint8_t pci_get_revision(uint8_t bus, uint8_t device, uint8_t function) {
    return pci_read_config(bus, device, function, PCI_CONFIG_REVISION_ID) & 0xFF;
}

/**
 * Get header type for a PCI device
 */
uint8_t pci_get_header_type(uint8_t bus, uint8_t device, uint8_t function) {
    return (pci_read_config(bus, device, function, PCI_CONFIG_HEADER_TYPE) >> 16) & 0xFF;
}

/**
 * Get base address register for a PCI device
 */
uint32_t pci_get_bar(uint8_t bus, uint8_t device, uint8_t function, uint8_t bar) {
    if (bar > 5) return 0; // Invalid BAR
    return pci_read_config(bus, device, function, PCI_CONFIG_BAR0 + (bar * 4));
}

/**
 * Get interrupt line for a PCI device
 */
uint8_t pci_get_interrupt_line(uint8_t bus, uint8_t device, uint8_t function) {
    return pci_read_config(bus, device, function, PCI_CONFIG_INTERRUPT_LINE) & 0xFF;
}

/**
 * Get interrupt pin for a PCI device
 */
uint8_t pci_get_interrupt_pin(uint8_t bus, uint8_t device, uint8_t function) {
    return (pci_read_config(bus, device, function, PCI_CONFIG_INTERRUPT_PIN) >> 8) & 0xFF;
}

/**
 * Get detailed information about a PCI device
 */
void pci_get_device_info(uint8_t bus, uint8_t device, uint8_t function, pci_device_info_t* info) {
    info->bus = bus;
    info->device = device;
    info->function = function;
    
    uint32_t vendor_device = pci_read_config(bus, device, function, PCI_CONFIG_VENDOR_ID);
    info->vendor_id = vendor_device & 0xFFFF;
    info->device_id = (vendor_device >> 16) & 0xFFFF;
    
    uint32_t class_info = pci_read_config(bus, device, function, PCI_CONFIG_CLASS);
    info->class_code = (class_info >> 24) & 0xFF;
    info->subclass_code = (class_info >> 16) & 0xFF;
    info->prog_if = (class_info >> 8) & 0xFF;
    info->revision = class_info & 0xFF;
    
    for (int i = 0; i < 6; i++) {
        info->bar[i] = pci_get_bar(bus, device, function, i);
    }
    
    info->interrupt_line = pci_get_interrupt_line(bus, device, function);
    info->interrupt_pin = pci_get_interrupt_pin(bus, device, function);
    
    uint8_t header_type = pci_get_header_type(bus, device, function);
    info->is_multi_function = (header_type & 0x80) != 0;
}

/**
 * Check all PCI buses and enumerate devices
 */
void pci_enumerate_devices(void (*callback)(pci_device_info_t* device_info)) {
    // Scan all possible bus numbers (0-255 for uint8_t)
    for (uint8_t bus = 0; bus < 255; bus++) {
        for (uint8_t device = 0; device < 32; device++) {
            for (uint8_t function = 0; function < 8; function++) {
                uint16_t vendor = pci_get_vendor(bus, device, function);
                if (vendor != 0xFFFF) {
                    pci_device_info_t device_info;
                    pci_get_device_info(bus, device, function, &device_info);
                    
                    if (callback) {
                        callback(&device_info);
                    }
                    
                    if (!device_info.is_multi_function) {
                        break; // Skip other functions if not a multifunction device
                    }
                }
            }
        }
    }
}

/**
 * Get string representation of device class
 */
const char* pci_get_device_class_string(uint8_t class_code) {
    if (class_code >= sizeof(_pci_class_names) / sizeof(_pci_class_names[0])) {
        return "Unknown";
    }
    return _pci_class_names[class_code];
}

/**
 * Poll for PCI devices and detect hot-plug events
 */
void pci_hotplug_poll(void) {
    // Store the current devices to detect changes
    pci_device_info_t old_devices[PCI_MAX_DEVICES];
    int old_count = _device_count;
    memcpy(old_devices, _devices, sizeof(pci_device_info_t) * _device_count);
    
    // Reset device count for new scan
    _device_count = 0;
    
    // Scan all buses
    for (uint8_t bus = 0; bus < 4; ++bus) {
        for (uint8_t dev = 0; dev < 32; ++dev) {
            for (uint8_t func = 0; func < 8; ++func) {
                uint16_t vendor = pci_get_vendor(bus, dev, func);
                if (vendor == 0xFFFF) {
                    if (func == 0) break;
                    continue;
                }
                
                uint16_t device_id = pci_get_device_id(bus, dev, func);
                
                // Check if device was already known
                bool known = false;
                for (int i = 0; i < old_count; ++i) {
                    if (old_devices[i].bus == bus && 
                        old_devices[i].device == dev &&
                        old_devices[i].function == func) {
                        known = true;
                        // Copy old device info to maintain state
                        if (_device_count < PCI_MAX_DEVICES) {
                            memcpy(&_devices[_device_count++], &old_devices[i], 
                                   sizeof(pci_device_info_t));
                        }
                        break;
                    }
                }
                
                // Handle new devices if we have space
                if (!known && _device_count < PCI_MAX_DEVICES) {
                    // Get device info
                    pci_get_device_info(bus, dev, func, &_devices[_device_count]);
                    
                    // Only print during initial scan
                    if (!_initial_scan_done) {
                        kprintf("PCI device at 0x%x:0x%x.%x\n", bus, dev, func);
                        kprintf("  Vendor: %04x, Device: %04x\n", vendor, device_id);
                        kprintf("  Class: %s (0x%x)\n", 
                               pci_get_device_class_string(_devices[_device_count].class_code),
                               _devices[_device_count].class_code);
                    }
                    _device_count++;  // Always increment counter
                }
                
                // Skip to next device if not multi-function
                if (func == 0 && !((pci_get_header_type(bus, dev, func) >> 7) & 1)) {
                    break;
                }
            }
        }
    }
    
    // Only print during initial scan
    if (!_initial_scan_done) {
        kprintf("\nInitial PCI scan complete - Found %d devices\n", _device_count);
        _initial_scan_done = true;
    }
}

/**
 * Poll for PCI devices silently (no messages)
 * Used for background polling to avoid console spam
 */
bool pci_hotplug_poll_silent(void) {
    // Use a temporary buffer for scanning
    pci_device_info_t new_devices[PCI_MAX_DEVICES];
    int new_count = 0;
    bool changes_detected = false;
    
    // Scan all buses silently
    for (uint8_t bus = 0; bus < 4; ++bus) {
        for (uint8_t dev = 0; dev < 32; ++dev) {
            for (uint8_t func = 0; func < 8; ++func) {
                uint16_t vendor = pci_get_vendor(bus, dev, func);
                if (vendor == 0xFFFF) {
                    // Skip to next device if function 0 is invalid
                    if (func == 0) break;
                    continue;
                }
                
                // Check if this device is already known
                bool known = false;
                for (int i = 0; i < _device_count; ++i) {
                    if (_devices[i].bus == bus && 
                        _devices[i].device == dev &&
                        _devices[i].function == func) {
                        known = true;
                        break;
                    }
                }
                
                if (!known && new_count < PCI_MAX_DEVICES) {
                    // New device found - get full info
                    pci_get_device_info(bus, dev, func, &new_devices[new_count++]);
                    changes_detected = true;
                }
                
                // If this is not a multi-function device, skip to next device
                if (func == 0 && !((pci_get_header_type(bus, dev, func) >> 7) & 1)) {
                    break;
                }
            }
        }
    }
    
    // Check if devices were removed
    if (new_count != _device_count) {
        changes_detected = true;
    }
    
    // Only update the global list if changes were detected
    if (changes_detected) {
        memcpy(_devices, new_devices, sizeof(pci_device_info_t) * new_count);
        _device_count = new_count;
    }
    
    return changes_detected;
}

/**
 * Check if a specific device is present
 */
bool pci_device_present(uint16_t vendor, uint16_t device_id) {
    for (int i = 0; i < _device_count; ++i) {
        if (_devices[i].vendor_id == vendor && _devices[i].device_id == device_id) {
            return true;
        }
    }
    return false;
}
