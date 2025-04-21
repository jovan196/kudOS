#ifndef _IDT_H
#define _IDT_H

#include <stdint.h>

struct IDTEntry {
    uint16_t offset_low;
    uint16_t selector;
    uint8_t zero;
    uint8_t type_attr;
    uint16_t offset_high;
} __attribute__((packed));

struct IDTR {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed));

extern struct IDTEntry _interrupt[256];
extern struct IDTR _idtr;

void idt_initialize(void);
void set_interrupt_gate(uint8_t int_vector, void *handler, uint8_t dpl);

#endif
