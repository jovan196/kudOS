#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>

#define PIT_FREQUENCY 1193182
#define TIMER_HZ 100

#define PIT_CHANNEL0 0x40
#define PIT_CHANNEL1 0x41  
#define PIT_CHANNEL2 0x42
#define PIT_COMMAND  0x43

#define PIT_SELECT_CHANNEL0 0x00
#define PIT_ACCESS_BOTH     0x30
#define PIT_MODE_RATE_GEN   0x04
#define PIT_BINARY          0x00

void timer_init(void);
void timer_handler(void);
uint32_t get_tick_count(void);

#endif