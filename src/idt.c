#include "header/cpu/idt.h"

struct IDTEntry _interrupt[256] = {};
struct IDTR _idtr = {};

void set_interrupt_gate(uint8_t int_vector, void *handler, uint8_t dpl) {
    uint32_t handler_address = (uint32_t) handler;
    _interrupt[int_vector].offset_low = handler_address & 0xFFFF;
    _interrupt[int_vector].selector = 0x08;
    _interrupt[int_vector].zero = 0;
    _interrupt[int_vector].type_attr = 0x8E | (dpl << 5);
    _interrupt[int_vector].offset_high = (handler_address >> 16) & 0xFFFF;
}

void idt_initialize(void) {
    _idtr.limit = sizeof(_interrupt) - 1;
    _idtr.base = (uint32_t) &_interrupt;
    __asm__ volatile("lidt %0" : : "m"(_idtr));
}

