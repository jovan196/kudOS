#define IRQ_KEYBOARD 1
#include "stdbool.h"
#include "mutex.h"

struct KeyboardDriverState {
    bool keyboard_input_on;
    char keyboard_buffer;
    bool buffer_ready;  // Flag indicating buffer has data
};

extern struct KeyboardDriverState keyboard_state;
extern mutex_t keyboard_mutex;

void keyboard_isr(void);
void keyboard_state_activate(void);
void keyboard_state_deactivate(void);
void get_keyboard_buffer(char *buf);
