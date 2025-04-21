#include "header/keyboard.h"
#include "header/portio.h"
#include "header/framebuffer.h"
#include "header/interrupt.h"

#define KEYBOARD_DATA_PORT 0x60

static const char keyboard_scancode_1_to_ascii_map[128] = {
    0,  27, '1','2','3','4','5','6','7','8','9','0','-','=', '\b', 
    '\t',                                                         
    'q','w','e','r','t','y','u','i','o','p','[',']','\n',          
    0,                                                             
    'a','s','d','f','g','h','j','k','l',';','\'','`',              
    0,                                                             
    '\\','z','x','c','v','b','n','m',',','.','/',                 
    0, '*',                                                        
    0, ' ',                                                        
};


char keyboard_read_char(void) {
    uint8_t scancode = in(KEYBOARD_DATA_PORT);
    if (scancode < 0x80) {
        return keyboard_scancode_1_to_ascii_map[scancode];
    }
    return 0;
}

// Global cursor untuk input keyboard
int cursor_row = 5;
int cursor_col = 0;

void keyboard_isr(void) {
    char c = keyboard_read_char();
    if (c != 0) {
        framebuffer_write(cursor_row, cursor_col, c, 0xF, 0);
        cursor_col++;
        if (cursor_col >= 80) {
            cursor_col = 0;
            cursor_row++;
            if (cursor_row >= 25) {
                cursor_row = 5; // untuk mereset kembali ke awal area input
            }
        }
    }
    pic_ack(1);
}
