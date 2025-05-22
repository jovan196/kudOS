#ifndef _PCI_HOTPLUG_H_
#define _PCI_HOTPLUG_H_

#include <stdbool.h>
#include <stdint.h>

// PCI device information structure
typedef struct {
    uint8_t bus;
    uint8_t device;
    uint8_t function;
    uint16_t vendor_id;
    uint16_t device_id;
    uint8_t class_code;
    uint8_t subclass_code;
    uint8_t prog_if;
    uint8_t revision;
    uint32_t bar[6];
    uint8_t interrupt_line;
    uint8_t interrupt_pin;
    bool is_multi_function;
} pci_device_info_t;

// Maximum number of PCI devices to track
#define PCI_MAX_DEVICES 64

// Global device list (accessible for shell commands)
extern pci_device_info_t _devices[PCI_MAX_DEVICES];
extern int _device_count;

// Utility function to print device info
void print_pci_device(pci_device_info_t* device);

// PCI Configuration Space registers
#define PCI_CONFIG_VENDOR_ID      0x00
#define PCI_CONFIG_DEVICE_ID      0x02
#define PCI_CONFIG_COMMAND        0x04
#define PCI_CONFIG_STATUS         0x06
#define PCI_CONFIG_REVISION_ID    0x08
#define PCI_CONFIG_PROG_IF        0x09
#define PCI_CONFIG_SUBCLASS       0x0A
#define PCI_CONFIG_CLASS          0x0B
#define PCI_CONFIG_CACHE_LINE     0x0C
#define PCI_CONFIG_LATENCY        0x0D
#define PCI_CONFIG_HEADER_TYPE    0x0E
#define PCI_CONFIG_BIST           0x0F
#define PCI_CONFIG_BAR0           0x10
#define PCI_CONFIG_BAR1           0x14
#define PCI_CONFIG_BAR2           0x18
#define PCI_CONFIG_BAR3           0x1C
#define PCI_CONFIG_BAR4           0x20
#define PCI_CONFIG_BAR5           0x24
#define PCI_CONFIG_CARDBUS_CIS    0x28
#define PCI_CONFIG_SUBSYS_VENDOR  0x2C
#define PCI_CONFIG_SUBSYS_ID      0x2E
#define PCI_CONFIG_EXP_ROM_BASE   0x30
#define PCI_CONFIG_CAPABILITIES   0x34
#define PCI_CONFIG_INTERRUPT_LINE 0x3C
#define PCI_CONFIG_INTERRUPT_PIN  0x3D
#define PCI_CONFIG_MIN_GRANT      0x3E
#define PCI_CONFIG_MAX_LATENCY    0x3F

// Device Class Codes
#define PCI_CLASS_UNCLASSIFIED         0x00
#define PCI_CLASS_STORAGE_CONTROLLER   0x01
#define PCI_CLASS_NETWORK_CONTROLLER   0x02
#define PCI_CLASS_DISPLAY_CONTROLLER   0x03
#define PCI_CLASS_MULTIMEDIA_DEVICE    0x04
#define PCI_CLASS_MEMORY_CONTROLLER    0x05
#define PCI_CLASS_BRIDGE_DEVICE        0x06
#define PCI_CLASS_COMMUNICATION_DEVICE 0x07
#define PCI_CLASS_SYSTEM_DEVICE        0x08
#define PCI_CLASS_INPUT_DEVICE         0x09
#define PCI_CLASS_DOCKING_STATION      0x0A
#define PCI_CLASS_PROCESSOR            0x0B
#define PCI_CLASS_SERIAL_BUS           0x0C
#define PCI_CLASS_WIRELESS_CONTROLLER  0x0D
#define PCI_CLASS_INTELLIGENT_IO       0x0E
#define PCI_CLASS_SATELLITE_DEVICE     0x0F
#define PCI_CLASS_ENCRYPTION_DEVICE    0x10
#define PCI_CLASS_DATA_ACQUISITION     0x11
#define PCI_CLASS_UNDEFINED            0xFF

// Function prototypes

// Function prototypes
void pci_hotplug_init(void);
void pci_hotplug_poll(void);
bool pci_hotplug_poll_silent(void);  // Silent version that returns true if changes detected
bool pci_device_present(uint16_t vendor, uint16_t device);

// Enhanced PCI functions
uint32_t pci_read_config(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset);
void pci_write_config(uint8_t bus, uint8_t device, uint8_t function, uint8_t offset, uint32_t value);
uint16_t pci_get_vendor(uint8_t bus, uint8_t device, uint8_t function);
uint16_t pci_get_device_id(uint8_t bus, uint8_t device, uint8_t function);
uint8_t pci_get_class(uint8_t bus, uint8_t device, uint8_t function);
uint8_t pci_get_subclass(uint8_t bus, uint8_t device, uint8_t function);
uint8_t pci_get_prog_if(uint8_t bus, uint8_t device, uint8_t function);
uint8_t pci_get_revision(uint8_t bus, uint8_t device, uint8_t function);
uint8_t pci_get_header_type(uint8_t bus, uint8_t device, uint8_t function);
uint32_t pci_get_bar(uint8_t bus, uint8_t device, uint8_t function, uint8_t bar);
uint8_t pci_get_interrupt_line(uint8_t bus, uint8_t device, uint8_t function);
uint8_t pci_get_interrupt_pin(uint8_t bus, uint8_t device, uint8_t function);
void pci_get_device_info(uint8_t bus, uint8_t device, uint8_t function, pci_device_info_t* info);
void pci_enumerate_devices(void (*callback)(pci_device_info_t* device_info));
const char* pci_get_device_class_string(uint8_t class_code);

#endif
