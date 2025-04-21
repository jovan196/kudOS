#define IRQ_KEYBOARD 1
#include "stdbool.h"

struct KeyboardDriverState {
    bool keyboard_input_on;
    char keyboard_buffer;
};

extern struct KeyboardDriverState keyboard_state;

void keyboard_isr(void);
void keyboard_state_activate(void);
void keyboard_state_deactivate(void);
void get_keyboard_buffer(char *buf);
